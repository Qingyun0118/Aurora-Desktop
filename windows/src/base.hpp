#pragma once
#include <windows.h>
#include "resource.h"
#include <windowsx.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shldisp.h>
#include <exdisp.h>
#include <shlguid.h>
#include <shlwapi.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <wtsapi32.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <winhttp.h>
#include <iphlpapi.h>
#include <algorithm>
#include <array>
#include <vector>
#include <map>
#include <set>
#include <cmath>
#include <ctime>
#include <memory>
#include <string>
#include <functional>
#include <utility>
#include <cstdint>
#include <cstring>

using std::wstring;
using std::vector;
using std::to_wstring;
using std::clamp;
using std::min;
using std::max;
using std::pair;
using std::move;

inline void setAppIcons(WNDCLASSEXW& wc){
    auto icon=[&](int x,int y){
        return static_cast<HICON>(LoadImageW(wc.hInstance,MAKEINTRESOURCEW(IDI_AURORA),
            IMAGE_ICON,GetSystemMetrics(x),GetSystemMetrics(y),LR_SHARED));
    };
    wc.hIcon=icon(SM_CXICON,SM_CYICON);
    wc.hIconSm=icon(SM_CXSMICON,SM_CYSMICON);
}

template<class T> struct Com {
    T *p=nullptr;
    ~Com(){reset();}
    Com()=default;
    Com(const Com&)=delete;
    Com& operator=(const Com&)=delete;
    T* operator->()const{return p;}
    operator T*()const{return p;}
    void reset(){if(p)p->Release();p=nullptr;}
    T** put(){reset();return &p;}
};
struct Handle {
    HANDLE h;
    explicit Handle(HANDLE value=nullptr):h(value){}
    Handle(const Handle&)=delete;
    ~Handle(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
    operator HANDLE()const{return h;}
};
wstring lower(wstring s){
    if(!s.empty()) CharLowerBuffW(s.data(), (DWORD)s.size());
    return s;
}
wstring leaf(const wstring& s){return s.substr(s.find_last_of(L"\\/")+1);}
bool exists(const wstring& path){return GetFileAttributesW(path.c_str())!=INVALID_FILE_ATTRIBUTES;}
wstring exePath(){
    wchar_t buf[32768]{};
    GetModuleFileNameW(nullptr,buf,32768);
    return buf;
}
wstring utf16(const std::string& s){
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),(int)s.size(),nullptr,0);
    wstring result(n,0);
    if(n)MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),(int)s.size(),result.data(),n);
    return result;
}
std::string utf8(const wstring& s){
    int n=WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),nullptr,0,nullptr,nullptr);
    std::string result(n,0);
    if(n)WideCharToMultiByte(CP_UTF8,0,s.data(),(int)s.size(),result.data(),n,nullptr,nullptr);
    return result;
}
wstring sysPath(const wchar_t *name){
    wchar_t buf[MAX_PATH]{};
    GetSystemDirectoryW(buf,MAX_PATH);
    return wstring(buf)+L"\\"+name;
}
wstring exe=exePath(), folder=exe.substr(0,exe.find_last_of(L'\\')), media=folder+L"\\media", stateDir;
bool testing=false;
// Delegate user-app launches to Explorer's desktop shell so spawned apps have
// explorer.exe as ParentProcessId (never folded under Aurora in Task Manager
// when hidden to the system tray). Falls back to ShellExecuteW if unavailable.
inline bool launchViaExplorer(const wstring& file,const wchar_t* args=nullptr,const wchar_t* dir=nullptr,const wchar_t* verb=L"open",int show=SW_SHOWNORMAL){
    if(file.empty())return false;
    Com<IShellWindows> sw;
    if(FAILED(CoCreateInstance(CLSID_ShellWindows,nullptr,CLSCTX_LOCAL_SERVER,IID_IShellWindows,(void**)sw.put()))||!sw)return false;
    VARIANT loc{};loc.vt=VT_I4;loc.lVal=CSIDL_DESKTOP;
    VARIANT empty{};long hwnd=0;
    Com<IDispatch> disp;
    if(FAILED(sw->FindWindowSW(&loc,&empty,SWC_DESKTOP,&hwnd,SWFO_NEEDDISPATCH,disp.put()))||!disp)return false;
    Com<IServiceProvider> sp;
    if(FAILED(disp->QueryInterface(IID_IServiceProvider,(void**)sp.put()))||!sp)return false;
    Com<IShellBrowser> sb;
    if(FAILED(sp->QueryService(SID_STopLevelBrowser,IID_IShellBrowser,(void**)sb.put()))||!sb)return false;
    Com<IShellView> sv;
    if(FAILED(sb->QueryActiveShellView(sv.put()))||!sv)return false;
    Com<IDispatch> bg;
    if(FAILED(sv->GetItemObject(SVGIO_BACKGROUND,IID_IDispatch,(void**)bg.put()))||!bg)return false;
    Com<IShellFolderViewDual> sfvd;
    if(FAILED(bg->QueryInterface(IID_IShellFolderViewDual,(void**)sfvd.put()))||!sfvd)return false;
    Com<IDispatch> appDisp;
    if(FAILED(sfvd->get_Application(appDisp.put()))||!appDisp)return false;
    Com<IShellDispatch2> sd;
    if(FAILED(appDisp->QueryInterface(IID_IShellDispatch2,(void**)sd.put()))||!sd)return false;
    BSTR bFile=SysAllocString(file.c_str());
    if(!bFile)return false;
    VARIANT vArgs{},vDir{},vVerb{},vShow{};
    if(args&&*args){vArgs.vt=VT_BSTR;vArgs.bstrVal=SysAllocString(args);}
    if(dir&&*dir){vDir.vt=VT_BSTR;vDir.bstrVal=SysAllocString(dir);}
    if(verb&&*verb){vVerb.vt=VT_BSTR;vVerb.bstrVal=SysAllocString(verb);}
    vShow.vt=VT_I4;vShow.lVal=show;
    HRESULT hr=sd->ShellExecute(bFile,vArgs,vDir,vVerb,vShow);
    SysFreeString(bFile);
    VariantClear(&vArgs);VariantClear(&vDir);VariantClear(&vVerb);
    return SUCCEEDED(hr);
}
void openItem(const wstring& target,const wchar_t* args=nullptr){
    if(launchViaExplorer(target,args,nullptr,L"open",SW_SHOWNORMAL))return;
    ShellExecuteW(nullptr,L"open",target.c_str(),args,nullptr,SW_SHOWNORMAL);
}
bool writeBytes(const wstring& path,const void* bytes,DWORD length){
    Handle h(CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr));
    DWORD done=0;
    return h!=INVALID_HANDLE_VALUE&&WriteFile(h,bytes,length,&done,nullptr)&&done==length;
}
void appendLog(const wstring& message){
    auto s=utf8(message+L"\r\n");
    Handle h(CreateFileW((stateDir+L"\\aurora.log").c_str(),FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr));
    DWORD n;
    if(h!=INVALID_HANDLE_VALUE) WriteFile(h,s.data(),DWORD(s.size()),&n,nullptr);
}
struct Ini {
    wstring path;
    void init(wstring name){path=stateDir+L"\\"+name+L".ini";}
    wstring get(const wstring& key,const wstring& fallback=L"")const{
        wchar_t value[4096]{};
        GetPrivateProfileStringW(L"Aurora",key.c_str(),fallback.c_str(),value,4096,path.c_str());
        return value;
    }
    int number(const wstring& key,int fallback)const{
        wstring v=get(key);
        return v.empty()?fallback:_wtoi(v.c_str());
    }
    bool set(const wstring& key,const wstring& value)const{
        if(!exists(path)&&!writeBytes(path,L"\xfeff",2))return false;
        return WritePrivateProfileStringW(L"Aurora",key.c_str(),value.c_str(),path.c_str())!=0;
    }
    bool set(const wstring& key,int value)const{return set(key,to_wstring(value));}
    void erase()const{DeleteFileW(path.c_str());}
};
Ini settings, before, session, cache;
bool paths(bool test){
    testing=test;
    wchar_t root[MAX_PATH]{};
    if(test){stateDir=folder+L"\\checks";}
    else{
        if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,root)))return false;
        stateDir=wstring(root)+L"\\AuroraDesktop";
    }
    if(!CreateDirectoryW(stateDir.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)return false;
    settings.init(L"settings");before.init(L"original");session.init(L"session");cache.init(L"weather");
    return true;
}
wstring explorerPath(){
    wchar_t path[MAX_PATH]{}; GetWindowsDirectoryW(path,MAX_PATH);return wstring(path)+L"\\explorer.exe";
}
struct Launcher {
    wstring path,args,work,name;
    bool same(const Launcher& other)const{
        return lower(path)==lower(other.path)&&args==other.args;
    }
};
constexpr int maxPins=64;
constexpr int presets[][2]={{150,250},{250,400},{450,650}};
enum Tool {Preferences,Trash,Start};
struct Options {
    bool dark=false,previews=true,peek=true,logo=true,cursor=false,lock=true;
    int lightAlpha=20,darkAlpha=30,accent=0,delay=250,peekDelay=400,peekOpacity=15,animation=150;
    wstring walls[2];
    vector<Launcher> pins;
    vector<int> tools={Preferences,Trash,Start};
    bool autostart=true,enabled=false;
    int preset()const{
        for(int i=0;i<3;i++)if(delay==presets[i][0]&&peekDelay==presets[i][1])return i;
        return -1;
    }
    void setPreset(int i){delay=presets[i][0];peekDelay=presets[i][1];}
    int indexOf(const Launcher& app)const{
        for(int i=0;i<int(pins.size());i++)if(app.same(pins[i]))return i;
        return -1;
    }
    // 'at' is a gap in the original list, before removing a duplicate.
    bool pin(Launcher app,int at){
        if(app.path.empty())return false;
        int old=indexOf(app);
        if(old>=0){
            app=pins[old];pins.erase(pins.begin()+old);
            if(old<at)--at;
        }else if(int(pins.size())>=maxPins)return false;
        pins.insert(pins.begin()+clamp(at,0,int(pins.size())),move(app));
        return true;
    }
    void load(){
        dark=settings.number(L"dark",0)!=0;
        logo=settings.number(L"logo",1)!=0;
        previews=settings.number(L"previews",1)!=0;
        peek=settings.number(L"peek",1)!=0;
        cursor=settings.number(L"cursor",0)!=0;
        lock=settings.number(L"lock",1)!=0;
        lightAlpha=clamp(settings.number(L"lightAlpha",20),0,100);
        darkAlpha=clamp(settings.number(L"darkAlpha",30),0,100);
        accent=clamp(settings.number(L"accent",0),0,7);
        delay=clamp(settings.number(L"delay",250),0,2000);
        animation=clamp(settings.number(L"animation",150),0,500);
        peekDelay=clamp(settings.number(L"peekDelay",400),0,2000);
        peekOpacity=clamp(settings.number(L"peekOpacity",15),0,100);
        walls[0]=settings.get(L"lightWall",media+L"\\wallpapers\\chihiro043.jpg");
        walls[1]=settings.get(L"darkWall",media+L"\\wallpapers\\majo011.jpg");
        autostart=settings.number(L"autostart",1)!=0;
        enabled=settings.number(L"desktopEnabled",0)!=0;
        tools.clear();
        for(int i=0;i<3;i++){
            int id=settings.number(L"tool"+to_wstring(i),i);
            if(id>=0&&id<3&&std::find(tools.begin(),tools.end(),id)==tools.end())tools.push_back(id);
        }
        if(tools.size()!=3)tools={Preferences,Trash,Start};
        pins.clear();
        // v1.0 supplied Explorer outside the list. Migrate once, even for an empty list.
        if(!settings.number(L"pinFormat",0))pins.push_back({explorerPath(),L"",L"",L"文件"});
        for(int i=0;i<clamp(settings.number(L"pins",0),0,maxPins);i++){
            auto key=L"pin"+to_wstring(i);
            Launcher app{settings.get(key),settings.get(key+L"Args"),settings.get(key+L"Work"),settings.get(key+L"Name")};
            if(!app.args.empty()&&app.args[0]==L':')app.args.erase(0,1);
            if(!app.path.empty()&&indexOf(app)<0)pins.push_back(move(app));
        }
    }
    void saveLayout(){
        for(int i=0;i<3;i++)settings.set(L"tool"+to_wstring(i),tools[i]);
        int oldCount=clamp(settings.number(L"pins",0),0,maxPins);
        for(int i=0;i<max(oldCount,int(pins.size()));i++){
            auto key=L"pin"+to_wstring(i);
            Launcher app=i<int(pins.size())?pins[i]:Launcher{};
            settings.set(key,app.path);
            // Protect matching outer quotes from GetPrivateProfileString.
            settings.set(key+L"Args",L":"+app.args);
            settings.set(key+L"Work",app.work);
            settings.set(key+L"Name",app.name);
        }
        settings.set(L"pins",int(pins.size()));
        settings.set(L"pinFormat",2);
    }
    void save(){
        settings.set(L"dark",dark);settings.set(L"logo",logo);
        settings.set(L"previews",previews);settings.set(L"peek",peek);
        settings.set(L"cursor",cursor);settings.set(L"lock",lock);
        settings.set(L"lightAlpha",lightAlpha);settings.set(L"darkAlpha",darkAlpha);
        settings.set(L"accent",accent);settings.set(L"delay",delay);
        settings.set(L"animation",animation);settings.set(L"peekDelay",peekDelay);
        settings.set(L"peekOpacity",peekOpacity);
        settings.set(L"lightWall",walls[0]);settings.set(L"darkWall",walls[1]);
        settings.set(L"autostart",autostart);
        settings.set(L"desktopEnabled",enabled);
        if(!settings.number(L"pinFormat",0))saveLayout();
    }
} opt;
constexpr unsigned accents[]={0x0860f2,0x9a57a3,0xe55e9c,0xed5f5d,0xe9873a,0xf3ba4b,0x79b757,0x8c8c8c};
const wchar_t* const scenes[]={L"chihiro043",L"totoro041",L"howl049",L"totoro001",L"majo038",L"majo011",L"totoro029",L"howl011",L"chihiro011",L"chihiro041"};
const wchar_t* const labels[]={L"海上列车",L"田野与积云",L"云中城堡",L"夏日乡间小屋",L"海边草坡",L"琪琪夜飞",L"雨夜等车",L"暮色中的移动城堡",L"夜幕中的汤屋",L"水中铁轨与无脸男"};
wstring gallery(int i){return media+L"\\wallpapers\\"+scenes[i]+L".jpg";}
unsigned accent(){return accents[opt.accent];}
constexpr wchar_t hostClass[]=L"AuroraDesktop.Controller.1";
constexpr UINT msgQuit=WM_APP+1,msgRestore=WM_APP+2,msgSettings=WM_APP+3,msgRefresh=WM_APP+4,msgWeather=WM_APP+5,msgClamp=WM_APP+6;
