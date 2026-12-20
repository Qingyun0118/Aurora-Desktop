#pragma once
#include "base.hpp"
#include <exdisp.h>
#include <shlguid.h>

// Operate on the live desktop folder, including after an Explorer restart.
// Never toggle blindly: an already hidden desktop is a valid initial state.
namespace DesktopView {
inline bool connect(Com<IFolderView2>& view){
    Com<IShellWindows> windows;
    Com<IDispatch> desktop;
    Com<IServiceProvider> services;
    Com<IShellBrowser> browser;
    Com<IShellView> shell;
    VARIANT location{},empty{};
    location.vt=VT_I4;location.lVal=CSIDL_DESKTOP;
    long hwnd=0;
    return SUCCEEDED(CoCreateInstance(CLSID_ShellWindows,nullptr,CLSCTX_ALL,IID_PPV_ARGS(windows.put())))&&
        windows->FindWindowSW(&location,&empty,SWC_DESKTOP,&hwnd,SWFO_NEEDDISPATCH,desktop.put())==S_OK&&desktop.p&&
        SUCCEEDED(desktop->QueryInterface(IID_PPV_ARGS(services.put())))&&
        SUCCEEDED(services->QueryService(SID_STopLevelBrowser,IID_PPV_ARGS(browser.put())))&&
        SUCCEEDED(browser->QueryActiveShellView(shell.put()))&&
        SUCCEEDED(shell->QueryInterface(IID_PPV_ARGS(view.put())));
}
inline bool query(IFolderView2* view,bool& hidden){
    DWORD flags=0;
    if(!view||FAILED(view->GetCurrentFolderFlags(&flags)))return false;
    hidden=(flags&FWF_NOICONS)!=0;
    return true;
}
inline bool read(bool& hidden){
    Com<IFolderView2> view;
    return connect(view)&&query(view,hidden);
}
inline bool apply(bool hidden,bool restoring=false){
    if(testing)return false;
    Com<IFolderView2> view;
    bool current=false;
    if(!connect(view)||!query(view,current))return false;
    if(current==hidden)return true;
    // Write the rollback value first, even if the process dies in the COM call.
    if(!restoring&&(!session.number(L"active",0)||
        (session.number(L"desktopIcons",-1)<0&&!session.set(L"desktopIcons",int(current)))))return false;
    return SUCCEEDED(view->SetCurrentFolderFlags(FWF_NOICONS,hidden?DWORD(FWF_NOICONS):0u))&&
           query(view,current)&&current==hidden;
}
inline bool restore(){
    const int prior=session.number(L"desktopIcons",-1);
    return prior<0||apply(prior!=0,true);
}
}
