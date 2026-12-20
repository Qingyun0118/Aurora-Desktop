#pragma once
#include "base.hpp"
#include "desktop_view.hpp"

DWORD processOf(HWND w){
    DWORD pid=0;
    GetWindowThreadProcessId(w,&pid);return pid;
}
HWND tray(){
    DWORD shell=processOf(GetShellWindow());
    if(shell){
        HWND w=nullptr;
        while((w=FindWindowExW(nullptr,w,L"Shell_TrayWnd",nullptr))!=nullptr)
            if(processOf(w)==shell)return w;
    }
    HWND w=nullptr;
    while((w=FindWindowExW(nullptr,w,L"Shell_TrayWnd",nullptr))!=nullptr)
        if(processOf(w)!=GetCurrentProcessId())return w;
    return nullptr;
}
wstring classOf(HWND w){
    wchar_t buf[192]{};
    GetClassNameW(w,buf,192);return buf;
}
wstring caption(HWND w){
    wchar_t buf[512]{};
    GetWindowTextW(w,buf,512);return buf;
}
wstring processPath(HWND w){
    Handle p(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,processOf(w)));
    wchar_t buf[4096]{}; DWORD n=4096;
    return p&&QueryFullProcessImageNameW(p,0,buf,&n)?buf:L"";
}
bool inside(HWND w,POINT pt,int pad=0){
    RECT r{};
    if(!IsWindowVisible(w)||!GetWindowRect(w,&r))return false;
    InflateRect(&r,pad,pad);
    return PtInRect(&r,pt);
}
RECT bounds(HWND w){
    RECT r{};
    if(FAILED(DwmGetWindowAttribute(w,DWMWA_EXTENDED_FRAME_BOUNDS,&r,sizeof r)))GetWindowRect(w,&r);
    return r;
}
bool fullscreen(HWND w,RECT screen){
    if(!w||IsIconic(w)||processOf(w)==GetCurrentProcessId())return false;
    auto c=classOf(w);
    if(c==L"WorkerW"||c==L"Progman"||c==L"Shell_TrayWnd"||c==L"Shell_SecondaryTrayWnd")return false;
    auto r=bounds(w);
    return r.left<=screen.left&&r.top<=screen.top&&r.right>=screen.right&&r.bottom>=screen.bottom;
}
struct Group{
    wstring path,name;
    vector<HWND> windows;
    bool fixed=false;
    wstring args,work;
    Launcher launcher()const{return {path,args,work,name};}
    bool pinnable()const{return !path.empty()&&leaf(lower(path))!=L"applicationframehost.exe";}
    void launch()const{
        if(path.empty())return;
        const wchar_t* a=args.empty()?nullptr:args.c_str();
        const wchar_t* w=work.empty()?nullptr:work.c_str();
        if(!launchViaExplorer(path,a,w,L"open",SW_SHOWNORMAL))
            ShellExecuteW(nullptr,L"open",path.c_str(),a,w,SW_SHOWNORMAL);
    }
};
bool launcherFromFile(const wstring& file,Launcher& app){
    auto ext=lower(PathFindExtensionW(file.c_str()));
    app={file,L"",L"",leaf(file)};
    if(ext==L".lnk"){
        Com<IShellLinkW> link;Com<IPersistFile> data;
        if(FAILED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(link.put())))||
           FAILED(link->QueryInterface(IID_PPV_ARGS(data.put())))||FAILED(data->Load(file.c_str(),STGM_READ)))return false;
        wchar_t target[4096]{},args[4096]{},work[4096]{};
        if(link->GetPath(target,4096,nullptr,0)!=S_OK||FAILED(link->GetArguments(args,4096))||
           FAILED(link->GetWorkingDirectory(work,4096))||wcslen(args)>=4094)return false;
        app={target,args,work,leaf(file).substr(0,leaf(file).size()-4)};
    }
    return lower(PathFindExtensionW(app.path.c_str()))==L".exe"&&
           !(GetFileAttributesW(app.path.c_str())&FILE_ATTRIBUTE_DIRECTORY);
}
vector<Group> pinnedGroups(){
    vector<Group> result;
    for(auto& pin:opt.pins)result.push_back({pin.path,pin.name.empty()?leaf(pin.path):pin.name,{},true,pin.args,pin.work});
    return result;
}
// Do not let pin order decide which launcher gets a window.
bool attachWindow(vector<Group>& list,const wstring& path,HWND window){
    if(path.empty()||leaf(lower(path))==L"applicationframehost.exe")return false;
    bool found=false;
    auto key=lower(path);
    for(auto& group:list)if(lower(group.path)==key){group.windows.push_back(window);found=true;}
    return found;
}
vector<wstring> temporaryOrder;
vector<Group> groups(){
    auto items=pinnedGroups();
    EnumWindows([](HWND w,LPARAM data)->BOOL{
        if(!IsWindowVisible(w)||processOf(w)==GetCurrentProcessId())return TRUE;
        LONG_PTR ex=GetWindowLongPtrW(w,GWL_EXSTYLE);
        if(!(ex&WS_EX_APPWINDOW)&&((ex&(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE))||GetWindow(w,GW_OWNER)))return TRUE;
        auto c=classOf(w);
        if(c==L"Progman"||c==L"WorkerW"||c==L"Shell_TrayWnd"||c==L"Shell_SecondaryTrayWnd")return TRUE;
        DWORD cloaked=0;
        DwmGetWindowAttribute(w,DWMWA_CLOAKED,&cloaked,sizeof(cloaked));
        if(cloaked||!GetWindowTextLengthW(w))return TRUE;
        auto path=processPath(w);
        auto key=lower(path);
        if(leaf(key)==L"explorer.exe"&&c!=L"CabinetWClass"&&c!=L"ExploreWClass")return TRUE;
        auto& list=*reinterpret_cast<vector<Group>*>(data);
        if(attachWindow(list,path,w))return TRUE;
        list.push_back({path,caption(w),{w},false});
        return TRUE;
    },(LPARAM)&items);
    auto rank=[](const Group& g){return std::find(temporaryOrder.begin(),temporaryOrder.end(),g.path);};
    if(!temporaryOrder.empty())std::stable_sort(items.begin()+opt.pins.size(),items.end(),
        [&](const Group& a,const Group& b){return rank(a)<rank(b);});
    return items;
}
void activateWindow(HWND w){
    if(!IsWindow(w))return;
    if(IsIconic(w))ShowWindowAsync(w,SW_RESTORE);
    SetForegroundWindow(w);
}
wstring themedIcon(const wstring& path){
    static const std::map<wstring,wstring> map={
        {L"explorer.exe",L"file-manager"},{L"chrome.exe",L"google-chrome"},{L"msedge.exe",L"microsoft-edge"},
        {L"firefox.exe",L"firefox"},{L"notepad.exe",L"accessories-text-editor"},{L"wechat.exe",L"wechat"},
        {L"weixin.exe",L"wechat"},{L"code.exe",L"visual-studio-code"},{L"telegram.exe",L"telegram"},
        {L"codex.exe",L"codex-desktop"},{L"windowsterminal.exe",L"terminal"},{L"cmd.exe",L"terminal"},
        {L"pwsh.exe",L"terminal"},{L"powershell.exe",L"terminal"},{L"zotero.exe",L"zotero"},
        {L"systemsettings.exe",L"preferences-system"},{L"calc.exe",L"calc"},{L"calculatorapp.exe",L"calc"},
        {L"photos.exe",L"eog"},{L"microsoft.photos.exe",L"eog"},{L"time.exe",L"preferences-system-time"},
        {L"microsoft.media.player.exe",L"gnome-music"},{L"windowscamera.exe",L"accessories-camera"},
        {L"snippingtool.exe",L"accessories-screenshot"},{L"7zfm.exe",L"file-roller"},{L"winrar.exe",L"file-roller"},
        {L"olk.exe",L"internet-mail"},{L"outlook.exe",L"internet-mail"},{L"winstore.app.exe",L"softwarecenter"},
        {L"taskmgr.exe",L"utilities-system-monitor"},{L"antigravity.exe",L"antigravity"},{L"chatgpt.exe",L"openai"}
    };
    auto it=map.find(lower(leaf(path)));
    return it==map.end()?L"":it->second;
}
bool recycleBinFull(){
    SHQUERYRBINFO info{sizeof(info)};
    return SUCCEEDED(SHQueryRecycleBinW(nullptr,&info))&&info.i64NumItems>0;
}
void systemKeys(WORD key){
    INPUT in[4]{};
    int count=key?4:2;
    for(int i=0;i<count;++i){
        in[i].type=INPUT_KEYBOARD;
        in[i].ki.wVk=(i==0||i==count-1)?VK_LWIN:key;
        if(i>=count/2)in[i].ki.dwFlags=KEYEVENTF_KEYUP;
    }
    SendInput(count,in,sizeof(INPUT));
}
wstring getWallpaper(){
    Com<IDesktopWallpaper> desk;
    if(SUCCEEDED(CoCreateInstance(CLSID_DesktopWallpaper,nullptr,CLSCTX_ALL,IID_PPV_ARGS(desk.put())))){
        LPWSTR all=nullptr;
        HRESULT hr=desk->GetWallpaper(nullptr,&all);
        wstring path=(hr==S_OK&&all)?all:L"";
        CoTaskMemFree(all);
        return path;
    }
    wchar_t path[4096]{};
    return SystemParametersInfoW(SPI_GETDESKWALLPAPER,4096,path,0)?path:L"";
}
bool setWallpaper(const wstring& path){
    return SystemParametersInfoW(SPI_SETDESKWALLPAPER,0,(PVOID)path.c_str(),SPIF_UPDATEINIFILE|SPIF_SENDCHANGE)!=FALSE;
}
// Save per-monitor pictures only when the original state is reproducible.
bool changeWallpaper(bool restore){
    if(testing)return false;
    const auto last=before.get(L"setWall"),original=before.get(L"oldWall");
    if(restore&&last.empty())return true;
    DWORD type=0,bytes=sizeof(type);
    if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Wallpapers",
        L"BackgroundType",RRF_RT_REG_DWORD,nullptr,&type,&bytes)==ERROR_SUCCESS&&type!=0){
        if(restore)return before.set(L"setWall",L"");
        return false;
    }
    auto current=getWallpaper();
    if(restore){
        if(lower(current)!=lower(last))return before.set(L"setWall",L"");
        if(original.empty()||!exists(original)||!setWallpaper(original)||lower(getWallpaper())!=lower(original))return false;
        return before.set(L"setWall",L"");
    }
    wstring target=opt.walls[opt.dark];
    if(!exists(target))return false;
    if(lower(current)==lower(target))return true;
    if(last.empty()||lower(current)!=lower(last)){
        Com<IDesktopWallpaper> desk;
        if(FAILED(CoCreateInstance(CLSID_DesktopWallpaper,nullptr,CLSCTX_ALL,IID_PPV_ARGS(desk.put()))))return false;
        DESKTOP_SLIDESHOW_STATE status{};
        if(FAILED(desk->GetStatus(&status))||(status&DSS_SLIDESHOW))return false;
        LPWSTR all=nullptr;
        HRESULT hr=desk->GetWallpaper(nullptr,&all);
        if(hr!=S_OK||!all||!*all){CoTaskMemFree(all);return false;}
        current=all;CoTaskMemFree(all);
        auto name=lower(leaf(current));
        if(!exists(current)||name==L"transcodedwallpaper"||name.find(L"cachedimage_")==0||
           !before.set(L"oldWall",current))return false;
    }
    if(!before.set(L"setWall",target))return false;
    if(!setWallpaper(target)){before.set(L"setWall",last);return false;}
    return lower(getWallpaper())==lower(target);
}
bool applyCursor(bool restore,bool validate=false){
    if(testing&&!validate)return false;
    static const pair<DWORD,const wchar_t*> cursors[]={
        {32512,L"Pointer.cur"},{32513,L"Text.cur"},{32514,L"Busy.ani"},{32515,L"Cross.cur"},
        {32516,L"Alternate.cur"},{32642,L"Dgn1.cur"},{32643,L"Dgn2.cur"},{32644,L"Horz.cur"},
        {32645,L"Vert.cur"},{32646,L"Move.cur"},{32648,L"Unavailable.cur"},{32649,L"Link.cur"},
        {32650,L"Work.ani"},{32651,L"Help.cur"}};
    if(restore){
        if(!before.number(L"cursor",0))return true;
        if(!SystemParametersInfoW(SPI_SETCURSORS,0,nullptr,0))return false;
        return before.set(L"cursor",0);
    }
    if(!validate&&!before.set(L"cursor",1))return false;
    for(auto &i:cursors){
        auto path=media+L"\\cursors\\"+i.second;
        HCURSOR h=LoadCursorFromFileW(path.c_str());
        if(validate){if(!h)return false;DestroyCursor(h);continue;}
        if(!h||!SetSystemCursor(h,i.first)){applyCursor(true);return false;}
    }
    return true;
}
int trayFlags(){
    APPBARDATA ab{};ab.cbSize=sizeof(ab);ab.hWnd=tray();
    return int(SHAppBarMessage(ABM_GETSTATE,&ab));
}
void setTrayFlags(int flags){
    APPBARDATA ab{};ab.cbSize=sizeof(ab);ab.hWnd=tray();ab.lParam=flags;
    SHAppBarMessage(ABM_SETSTATE,&ab);
}
void showTray(bool visible){
    HWND bar=tray();
    if(bar&&IsWindowVisible(bar)!=visible)ShowWindowAsync(bar,visible?SW_SHOWNOACTIVATE:SW_HIDE);
}
bool recoverTray(){
    if(!session.number(L"active",0))return true;
    if(testing){
        session.set(L"recovered",1);
        return session.set(L"active",0);
    }
    int flags=session.number(L"flags",0);
    // Explorer can deliver a delayed hide after acknowledging ABM_SETSTATE.
    // Do not clear the journal until visibility survives that animation.
    int stable=0;
    for(int i=0;i<40;i++){
        if(tray()){
            if(trayFlags()!=flags){setTrayFlags(flags);stable=0;}
            if(!IsWindowVisible(tray())){showTray(true);stable=0;}
            else if(++stable>=13){
                if(!DesktopView::restore())continue;
                if(before.number(L"cursor",0))applyCursor(true);
                session.erase();
                return true;
            }
        }else stable=0;
        Sleep(100);
    }
    appendLog(L"任务栏或桌面图标还原未确认，请运行 Aurora.exe --restore 重试。");
    return false;
}
wstring guardName(DWORD pid,const wchar_t *suffix){
    return L"Local\\AuroraDesktop."+to_wstring(pid)+suffix;
}
int guardian(DWORD pid){
    Handle parent(OpenProcess(SYNCHRONIZE,FALSE,pid));
    Handle ready(OpenEventW(EVENT_MODIFY_STATE,FALSE,guardName(pid,L".ready").c_str()));
    Handle done(OpenEventW(SYNCHRONIZE,FALSE,guardName(pid,L".done").c_str()));
    if(!parent||!ready||!done)return 2;
    HANDLE wait[]={parent,done};
    SetEvent(ready);
    if(WaitForMultipleObjects(2,wait,FALSE,INFINITE)==WAIT_OBJECT_0&&session.number(L"owner",0)==int(pid))
        return recoverTray()?0:1;
    return 0;
}
struct Recovery {
    HANDLE done=nullptr,process=nullptr;
    bool start(){
        if(process)return true;
        DWORD pid=GetCurrentProcessId();
        Handle ready(CreateEventW(nullptr,TRUE,FALSE,guardName(pid,L".ready").c_str()));
        done=CreateEventW(nullptr,TRUE,FALSE,guardName(pid,L".done").c_str());
        STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
        wstring command=L"\""+exe+L"\" "+(testing?L"--test-guard ":L"--guard ")+to_wstring(pid);
        if(ready&&done&&CreateProcessW(exe.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi)){
            CloseHandle(pi.hThread);process=pi.hProcess;
            if(WaitForSingleObject(ready,5000)==WAIT_OBJECT_0&&session.set(L"owner",int(pid))&&
               session.set(L"flags",testing?0:trayFlags())&&session.set(L"active",1))return true;
        }
        stop();return false;
    }
    void stop(){
        if(done){SetEvent(done);CloseHandle(done);done=nullptr;}
        if(process){WaitForSingleObject(process,2000);CloseHandle(process);process=nullptr;}
    }
} recovery;
struct Appbar {
    HWND hwnd=nullptr;
    UINT callback=WM_APP+31;
    bool registered=false;
    bool busy=false;
    RECT committed{};
    RECT reserve(RECT screen,int height){
        RECT wanted=screen;wanted.bottom=wanted.top+height;
        if(busy)return wanted;
        busy=true;
        APPBARDATA data{};data.cbSize=sizeof(data);data.hWnd=hwnd;
        data.uCallbackMessage=callback;data.uEdge=ABE_TOP;
        if(!registered){committed={};registered=SHAppBarMessage(ABM_NEW,&data)!=0;}
        if(registered){
            data.rc=wanted;SHAppBarMessage(ABM_QUERYPOS,&data);
            data.rc.bottom=data.rc.top+height;
            if(!EqualRect(&committed,&data.rc)){
                SHAppBarMessage(ABM_SETPOS,&data);
                committed=data.rc;
            }
            wanted=data.rc;
        }
        busy=false;return wanted;
    }
    void remove(){
        if(!registered)return;
        registered=false;
        APPBARDATA ab{};ab.cbSize=sizeof(ab);ab.hWnd=hwnd;SHAppBarMessage(ABM_REMOVE,&ab);
    }
} appbar;
