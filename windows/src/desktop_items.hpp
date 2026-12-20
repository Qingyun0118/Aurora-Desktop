#pragma once
#include "organizer.hpp"
#include <mutex>
#include <condition_variable>
#include <thread>
#include <deque>

namespace DesktopItems {
inline wstring parsingName(PCIDLIST_ABSOLUTE pidl,SIGDN format=SIGDN_DESKTOPABSOLUTEPARSING){
    PWSTR value=nullptr;
    if(!pidl||FAILED(SHGetNameFromIDList(pidl,format,&value)))return {};
    wstring result=value?value:L"";CoTaskMemFree(value);return result;
}
// Shell enumeration merges the actual user and public desktops, including
// redirection and visible virtual objects. Do not follow folder contents.
inline bool enumerate(vector<DeskItem>& items){
    Com<IShellFolder> desktop;
    Com<IEnumIDList> children;
    if(FAILED(SHGetDesktopFolder(desktop.put())))return false;
    HRESULT hr=desktop->EnumObjects(nullptr,SHCONTF_FOLDERS|SHCONTF_NONFOLDERS,children.put());
    if(hr==S_FALSE)return true;
    if(FAILED(hr)||!children.p)return false;
    std::set<wstring> seen;
    PITEMID_CHILD child=nullptr;
    while((hr=children->Next(1,&child,nullptr))==S_OK){
        auto pidl=reinterpret_cast<PCIDLIST_ABSOLUTE>(child);
        auto path=parsingName(pidl),name=parsingName(pidl,SIGDN_NORMALDISPLAY);
        SFGAOF attr=SFGAO_FOLDER|SFGAO_LINK|SFGAO_HIDDEN;
        PCUITEMID_CHILD entry=child;
        if(FAILED(desktop->GetAttributesOf(1,&entry,&attr)))attr=0;
        CoTaskMemFree(child);
        if(path.empty()||(attr&SFGAO_HIDDEN))continue;
        if(name.empty())name=leaf(path);
        auto id=lower(path);
        if(seen.insert(id).second)
            items.push_back({move(id),move(name),move(path),0,(attr&SFGAO_FOLDER)&&!(attr&SFGAO_LINK)});
    }
    std::sort(items.begin(),items.end(),[](auto& a,auto& b){
        int order=StrCmpLogicalW(a.name.c_str(),b.name.c_str());
        return order?order<0:a.id<b.id;
    });
    return hr==S_FALSE;
}

// Only fetch icons for visible tiles. Shell icon extraction (especially a
// shortcut on a sync provider) must not block input or search composition.
struct IconLoader {
    struct Result {wstring path;HICON icon;};
    std::mutex lock;
    std::condition_variable signal;
    std::thread worker;
    bool done=false;
    std::deque<wstring> pending;
    vector<Result> ready;
    std::map<wstring,Com<IWICBitmap>> cache;
    void work(HWND owner){
        HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        for(;;){
            std::unique_lock<std::mutex> guard(lock);
            signal.wait(guard,[&]{return done||!pending.empty();});
            if(done)break;
            auto path=move(pending.front());pending.pop_front();guard.unlock();
            SHFILEINFOW info{};
            PIDLIST_ABSOLUTE pidl=nullptr;
            if(SUCCEEDED(SHParseDisplayName(path.c_str(),nullptr,&pidl,0,nullptr))){
                SHGetFileInfoW(reinterpret_cast<LPCWSTR>(pidl),0,&info,sizeof(info),SHGFI_PIDL|SHGFI_ICON|SHGFI_LARGEICON);
                CoTaskMemFree(pidl);
            }
            guard.lock();
            ready.push_back({move(path),info.hIcon});
            if(ready.size()==1)PostMessageW(owner,msgDeskIcon,0,0);
        }
        if(SUCCEEDED(init))CoUninitialize();
    }
    void request(const wstring& path){
        if(!worker.joinable())worker=std::thread(&IconLoader::work,this,host);
        std::lock_guard<std::mutex> guard(lock);
        pending.push_back(path);signal.notify_one();
    }
    bool collect(){
        vector<Result> batch;
        {std::lock_guard<std::mutex> guard(lock);batch.swap(ready);}
        bool updated=false;
        for(auto& result:batch)if(result.icon){
            auto it=cache.find(result.path);
            if(it!=cache.end()&&SUCCEEDED(wic->CreateBitmapFromHICON(result.icon,it->second.put())))updated=true;
            DestroyIcon(result.icon);
        }
        return updated;
    }
    void releaseIdle(){
        // An extraction already in progress can still post a result. collect()
        // discards it if its tile is no longer in the cache.
        cache.clear();
        std::lock_guard<std::mutex> guard(lock);
        pending.clear();
        for(auto& result:ready)if(result.icon)DestroyIcon(result.icon);
        ready.clear();
    }
    void stop(){
        if(worker.joinable()){
            {std::lock_guard<std::mutex> guard(lock);done=true;signal.notify_one();}
            worker.join();
        }
        cache.clear();collect();
    }
} icons;

vector<ULONG> notifications;
inline void unwatch(){
    for(auto id:notifications)SHChangeNotifyDeregister(id);
    notifications.clear();
}
inline void watch(){
    unwatch();
    if(testing)return;
    for(int root:{CSIDL_DESKTOP,CSIDL_DESKTOPDIRECTORY,CSIDL_COMMON_DESKTOPDIRECTORY}){
        PIDLIST_ABSOLUTE folder=nullptr;
        if(FAILED(SHGetFolderLocation(nullptr,root,nullptr,0,&folder)))continue;
        SHChangeNotifyEntry item{folder,FALSE};
        const LONG events=SHCNE_CREATE|SHCNE_DELETE|SHCNE_MKDIR|SHCNE_RMDIR|SHCNE_RENAMEITEM|
                          SHCNE_RENAMEFOLDER|SHCNE_UPDATEDIR|SHCNE_UPDATEITEM|SHCNE_ATTRIBUTES;
        auto id=SHChangeNotifyRegister(host,SHCNRF_ShellLevel|SHCNRF_InterruptLevel|SHCNRF_NewDelivery,
                                       events,msgDeskFiles,1,&item);
        if(id)notifications.push_back(id);
        CoTaskMemFree(folder);
    }
}
inline void event(WPARAM wp,LPARAM lp){
    PIDLIST_ABSOLUTE* ids=nullptr;LONG what=0;
    auto token=SHChangeNotification_Lock(reinterpret_cast<HANDLE>(wp),DWORD(lp),&ids,&what);
    if(!token)return;
    wstring from,to;
    if(ids&&ids[0]){
        from=parsingName(ids[0]);
        if(what&(SHCNE_RENAMEITEM|SHCNE_RENAMEFOLDER))to=parsingName(ids[1]);
    }
    SHChangeNotification_Unlock(token);
    if(!from.empty()){
        if(!to.empty())organizer.moved(lower(from),lower(to));
        if(what&(SHCNE_DELETE|SHCNE_RMDIR)){
            auto pos=organizer.membership.find(lower(from));
            if(pos!=organizer.membership.end()){
                auto next=organizer;
                next.membership.erase(pos->first);
                organizer.commit(move(next),false);
            }
        }
        icons.cache.erase(from);
    }
}
}
inline bool Organizer::refresh(){
    vector<DeskItem> fresh;
    if(!DesktopItems::enumerate(fresh))return false;
    std::set<wstring> alive;
    for(auto& entry:fresh)alive.insert(entry.path);
    auto& cache=DesktopItems::icons.cache;
    for(auto it=cache.begin();it!=cache.end();)
        if(!alive.count(it->first))it=cache.erase(it);else ++it;
    // Unrelated Shell notifications must not cancel a drag or reset search.
    bool same=loaded&&items.size()==fresh.size();
    for(size_t n=0;same&&n<items.size();++n){
        const auto& a=items[n];auto& b=fresh[n];
        auto it=membership.find(b.id);
        b.zone=it==membership.end()?0:it->second;
        same=a.path==b.path&&a.name==b.name&&a.folder==b.folder&&a.zone==b.zone;
    }
    if(same){
        if(host&&!stopping)PostMessageW(host,msgDeskIcon,0,1);
        return true;
    }
    items=move(fresh);regroup();loaded=true;changed();return true;
}
inline void Organizer::icon(Canvas& canvas,const DeskItem& item,Box box){
    if(!item.path.empty()&&(!testing||exists(item.path))){
        auto& icons=DesktopItems::icons;
        auto result=icons.cache.try_emplace(item.path);
        if(result.second)icons.request(item.path);
        if(result.first->second.p&&canvas.drawSource(result.first->second,box))return;
    }
    canvas.round(box,box.w*.22f,accent(),.13f);
    canvas.glyph(item.folder?0xe8b7:0xe8a5,box,box.w*.55f,accent());
}
inline bool Organizer::launch(const wstring& id){
    if(testing)return false;
    for(auto& item:items)if(item.id==id){
        const wstring path=item.path;
        if(!path.empty()&&exists(path)&&launchViaExplorer(path,nullptr,nullptr,L"open",SW_SHOWNORMAL))return true;
        PIDLIST_ABSOLUTE pidl=nullptr;
        if(FAILED(SHParseDisplayName(path.c_str(),nullptr,&pidl,0,nullptr)))break;
        SHELLEXECUTEINFOW info{sizeof(info)};
        info.fMask=SEE_MASK_IDLIST|SEE_MASK_NOASYNC;
        info.lpIDList=pidl;info.nShow=SW_SHOWNORMAL;
        bool ok=ShellExecuteExW(&info)!=FALSE;
        CoTaskMemFree(pidl);return ok;
    }
    return false;
}
