#pragma once
#include "desktop.hpp"

constexpr UINT msgOrganizer=WM_APP+40,msgDeskFiles=WM_APP+41,msgDeskIcon=WM_APP+42;
struct DeskItem {
    wstring id,name,path;
    int zone=0;
    bool folder=false;
};
struct DeskZone {
    int id=0;
    wstring name;
    RECT bounds{};
};
struct Organizer {
    bool enabled=false,hidden=false,loaded=false;
    unsigned revision=0;
    vector<DeskItem> items;
    vector<DeskZone> zones={{0,L"待整理"}};
    std::map<wstring,int> membership;
    bool read(),save() const;
    bool commit(Organizer&& next,bool notify=true);
    bool refresh();
    bool setState(bool group,bool collapsed);
    void changed();
    int create(const wstring& name);
    bool assign(const vector<wstring>& ids,int zone);
    bool rename(int zone,const wstring& name);
    bool dissolve(int zone);
    bool place(int zone,RECT bounds);
    bool launch(const wstring& id);
    void icon(Canvas& c,const DeskItem& item,Box box);
    DeskZone* findZone(int zone){
        for(auto& group:zones)if(group.id==zone)return &group;
        return nullptr;
    }
    bool moved(const wstring& from,const wstring& to);
    void regroup(){
        for(auto& item:items){
            auto it=membership.find(item.id);
            item.zone=it==membership.end()?0:it->second;
        }
    }
};
inline Organizer organizer;

inline wstring trimZoneName(const wstring& name){
    auto i=name.find_first_not_of(L" \t\r\n　");
    return i==wstring::npos?L"":name.substr(i,name.find_last_not_of(L" \t\r\n　")-i+1);
}
inline INT_PTR CALLBACK zoneDialog(HWND window,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_INITDIALOG){
        SetWindowLongPtrW(window,DWLP_USER,lp);
        auto& name=*reinterpret_cast<wstring*>(lp);
        if(!name.empty())SetWindowTextW(window,L"Aurora · 重命名分区");
        SendDlgItemMessageW(window,101,EM_SETLIMITTEXT,32,0);
        SetDlgItemTextW(window,101,name.c_str());
        SendDlgItemMessageW(window,101,EM_SETSEL,0,-1);
        return TRUE;
    }
    if(msg!=WM_COMMAND)return FALSE;
    if(LOWORD(wp)==IDCANCEL){EndDialog(window,IDCANCEL);return TRUE;}
    if(LOWORD(wp)!=IDOK)return FALSE;
    auto& original=*reinterpret_cast<wstring*>(GetWindowLongPtrW(window,DWLP_USER));
    wchar_t buf[33]{};GetDlgItemTextW(window,101,buf,33);
    auto value=trimZoneName(buf);
    bool duplicate=false;
    for(auto& zone:organizer.zones)
        if(lower(zone.name)==lower(value)&&zone.name!=original)duplicate=true;
    if(value.empty()||duplicate){
        MessageBoxW(window,duplicate?L"该分区已存在，请换一个名称。":L"请输入分区名称。",L"Aurora",MB_OK|MB_ICONINFORMATION);
        return TRUE;
    }
    original=value;EndDialog(window,IDOK);return TRUE;
}
inline bool zoneName(HWND owner,wstring& name){
    return DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(102),owner,zoneDialog,
                           reinterpret_cast<LPARAM>(&name))==IDOK;
}

// This file only stores preferences and references. A saved string can never
// be launched directly: launch() must resolve a currently enumerated entry.
inline wstring organizerPath(){return stateDir+L"\\desktop-v1.dat";}
inline bool Organizer::save() const{
    wstring data=L"AuroraDesktop1\t"+to_wstring(enabled)+L"\t"+to_wstring(hidden)+L"\n";
    for(auto& z:zones){
        const auto& r=z.bounds;
        data+=L"Z\t"+to_wstring(z.id)+L"\t"+to_wstring(r.left)+L"\t"+to_wstring(r.top)+L"\t"+
              to_wstring(r.right)+L"\t"+to_wstring(r.bottom)+L"\t"+z.name+L"\n";
    }
    for(auto& pair:membership)data+=L"I\t"+to_wstring(pair.second)+L"\t"+pair.first+L"\n";
    auto bytes=utf8(data);
    const auto path=organizerPath(),temp=path+L".tmp";
    return !bytes.empty()&&bytes.size()<=16*1024*1024&&writeBytes(temp,bytes.data(),DWORD(bytes.size()))&&
           MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
inline bool Organizer::read(){
    Handle f(CreateFileW(organizerPath().c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
    if(f==INVALID_HANDLE_VALUE)return GetLastError()==ERROR_FILE_NOT_FOUND;
    DWORD bytes=GetFileSize(f,nullptr),n=0;
    if(!bytes||bytes>16*1024*1024)return false;
    std::string raw(bytes,0);
    if(!ReadFile(f,raw.data(),bytes,&n,nullptr)||n!=bytes)return false;
    auto data=utf16(raw);
    if(data.empty()||data.back()!=L'\n'||data.find(L'\0')!=wstring::npos)return false;
    Organizer next;
    next.zones.clear();
    for(size_t start=0;start<data.size();){
        const auto end=data.find(L'\n',start);
        auto line=data.substr(start,end-start);
        if(!start){
            if(line.size()!=18||line.substr(0,15)!=L"AuroraDesktop1\t"||
               line[16]!=L'\t'||line[15]<L'0'||line[15]>L'1'||line[17]<L'0'||line[17]>L'1')return false;
            next.enabled=line[15]==L'1';next.hidden=line.back()==L'1';
        }else{
            if(line.size()<5||line[1]!=L'\t')return false;
            size_t pos=2;
            auto field=[&](int& value){
                wchar_t* stop=nullptr;
                auto p=line.c_str()+pos;
                long v=wcstol(p,&stop,10);
                if(stop==p||*stop!=L'\t'||v< -1000000||v>1000000)return false;
                value=int(v);pos=size_t(stop-line.c_str())+1;return true;
            };
            int id=0;
            if(!field(id)||id<0)return false;
            if(line.front()==L'Z'){
                int x,y,r,b;
                if(!field(x)||!field(y)||!field(r)||!field(b)||pos>=line.size()||next.findZone(id))return false;
                next.zones.push_back({id,line.substr(pos),{x,y,r,b}});
            }else if(line.front()==L'I'&&id&&next.findZone(id)&&pos<line.size()){
                next.membership[line.substr(pos)]=id;
            }else return false;
        }
        start=end+1;
    }
    if(next.zones.empty()||next.zones.front().id!=0)return false;
    *this=move(next);return true;
}
inline void Organizer::changed(){
    ++revision;
    if(host&&!stopping)PostMessageW(host,msgOrganizer,0,0);
}
inline bool Organizer::commit(Organizer&& next,bool notify){
    if(!next.save()){notice=L"未能保存桌面分区，请检查本地存储空间。";appendLog(notice);return false;}
    // Keep published item storage stable during pointer drags and paint.
    zones=move(next.zones);membership=move(next.membership);enabled=next.enabled;hidden=next.hidden;
    if(notify){regroup();changed();}
    return true;
}
inline bool Organizer::setState(bool group,bool collapsed){
    Organizer next=*this;next.enabled=group;next.hidden=collapsed;
    return commit(move(next));
}
inline bool validZoneName(const wstring& name){
    return !name.empty()&&name.size()<=32&&name.find_first_of(L"\t\r\n")==wstring::npos;
}
inline int Organizer::create(const wstring& name){
    auto clean=trimZoneName(name);
    if(!validZoneName(clean))return -1;
    int id=1;
    for(auto& z:zones){
        if(lower(z.name)==lower(clean))return -1;
        id=max(id,z.id+1);
    }
    if(id>1000000)return -1;
    Organizer next=*this;next.zones.push_back({id,clean});
    return commit(move(next))?id:-1;
}
inline bool Organizer::rename(int zone,const wstring& name){
    auto clean=trimZoneName(name);
    if(zone<=0||!findZone(zone)||!validZoneName(clean))return false;
    for(auto& z:zones)if(zone!=z.id&&lower(z.name)==lower(clean))return false;
    Organizer next=*this;next.findZone(zone)->name=clean;
    return commit(move(next));
}
inline bool Organizer::place(int zone,RECT rect){
    auto current=findZone(zone);
    if(!current||IsRectEmpty(&rect))return false;
    if(EqualRect(&current->bounds,&rect))return true;
    auto prior=current->bounds;current->bounds=rect;
    if(save())return true;
    current->bounds=prior;return false;
}
inline bool Organizer::assign(const vector<wstring>& ids,int zone){
    if(!findZone(zone)||ids.empty())return false;
    std::set<wstring> pending(ids.begin(),ids.end());
    Organizer next=*this;
    for(auto& item:items)if(pending.erase(item.id)){
        if(zone)next.membership[item.id]=zone;
        else next.membership.erase(item.id);
    }
    return pending.empty()&&commit(move(next));
}
inline bool Organizer::dissolve(int zone){
    if(zone<=0||!findZone(zone))return false;
    Organizer next=*this;
    auto& groups=next.zones;
    groups.erase(std::remove_if(groups.begin(),groups.end(),[&](const DeskZone& z){return z.id==zone;}),groups.end());
    for(auto it=next.membership.begin();it!=next.membership.end();)
        if(it->second==zone)it=next.membership.erase(it);else ++it;
    return commit(move(next));
}
inline bool Organizer::moved(const wstring& from,const wstring& to){
    auto it=membership.find(from);
    if(it==membership.end()||from==to||to.empty())return false;
    Organizer next=*this;next.membership[to]=it->second;next.membership.erase(from);
    return commit(move(next),false);
}
