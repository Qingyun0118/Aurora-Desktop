#pragma once
#include "desktop_items.hpp"
#include "zones.hpp"
#include "drawer.hpp"
#include <oleacc.h>

namespace DesktopControl {
constexpr UINT_PTR watchTimer=40,filesTimer=41,iconsTimer=42;
inline bool initialized=false,unreadable=false,busy=false,showing=false,viewReady=false;
inline int failStreak=0;
inline ULONGLONG nextRetry=0;
inline bool needIconsHidden(bool grouped,bool collapsed){return grouped||collapsed;}

// The shell owns all ordinary desktop clicks. Raw input only observes mouse
// buttons and never consumes a drag, a shortcut double click or a selection.
struct Clicks {
    bool pressed=false,first=false;
    POINT down{},previous{};
    DWORD since=0;
    void reset(){pressed=first=false;}
    void begin(POINT point,bool blank){
        pressed=blank;down=point;if(!blank)first=false;
    }
    void motion(POINT point){
        if(pressed&&(abs(point.x-down.x)>=GetSystemMetrics(SM_CXDRAG)||
                     abs(point.y-down.y)>=GetSystemMetrics(SM_CYDRAG)))reset();
    }
    bool release(POINT point,DWORD when,bool blank){
        motion(point);
        if(!pressed||!blank){reset();return false;}
        pressed=false;
        if(first&&when-since<=GetDoubleClickTime()&&
           2*abs(point.x-previous.x)<=GetSystemMetrics(SM_CXDOUBLECLK)&&
           2*abs(point.y-previous.y)<=GetSystemMetrics(SM_CYDOUBLECLK)){
            first=false;return true;
        }
        previous=point;since=when;first=true;return false;
    }
} clicks;
inline bool blank(POINT p){
    HWND window=WindowFromPoint(p);
    if(!window||processOf(window)!=processOf(GetShellWindow()))return false;
    auto root=classOf(GetAncestor(window,GA_ROOT));
    if(root!=L"Progman"&&root!=L"WorkerW")return false;
    auto cls=classOf(window);
    if(cls==L"WorkerW"||cls==L"Progman"||cls==L"SHELLDLL_DefView")return true;
    if(cls!=L"SysListView32"||classOf(GetParent(window))!=L"SHELLDLL_DefView")return false;
    Com<IAccessible> accessible;
    VARIANT child{},role{};
    if(FAILED(AccessibleObjectFromPoint(p,accessible.put(),&child)))return false;
    bool ok=child.vt==VT_I4&&child.lVal==CHILDID_SELF&&
            SUCCEEDED(accessible->get_accRole(child,&role))&&role.vt==VT_I4&&
            (role.lVal==ROLE_SYSTEM_LIST||role.lVal==ROLE_SYSTEM_CLIENT);
    VariantClear(&child);VariantClear(&role);return ok;
}
inline bool listen(bool on){
    clicks.reset();
    RAWINPUTDEVICE mouse{1,2,DWORD(on?RIDEV_INPUTSINK:RIDEV_REMOVE),on?host:nullptr};
    return RegisterRawInputDevices(&mouse,1,sizeof(mouse))!=FALSE;
}
inline void showDrawer(){
    hideDock(true);
    if(!drawerWindow&&(!organizer.loaded||DesktopItems::notifications.empty())&&!organizer.refresh()){
        notice=L"暂时无法读取桌面，请稍后再试。";paintCenter();return;
    }
    toggleDrawer();
}
inline bool visible(){
    return initialized&&active&&!stopping&&!locked&&organizer.enabled&&!organizer.hidden;
}
inline void render(){
    if(locked||stopping)closeDrawer();else if(drawerWindow)refreshDrawer();
    if(!visible()||!viewReady){
        if(showing)syncZones(false);
        showing=false;
        if(!drawerWindow)DesktopItems::icons.releaseIdle();
    }else if(!busy){
        showing=syncZones(true);
        if(showing){
            failStreak=0;nextRetry=0;
        }else{
            syncZones(false);
            viewReady=false;
            ++failStreak;
            nextRetry=GetTickCount64()+min<ULONGLONG>(30000ULL,2500ULL*failStreak);
            DesktopView::apply(false);
            notice=L"无法显示分区，已请求恢复桌面图标。";
        }
    }
}
inline bool reconcile(){
    if(!initialized||!active||busy||locked)return true;
    busy=true;
    const bool grouped=organizer.enabled,hidden=organizer.hidden;
    bool ok=true;
    if(grouped&&!hidden&&!organizer.loaded)ok=organizer.refresh();
    if(ok)ok=DesktopView::apply(needIconsHidden(grouped,hidden));
    busy=false;viewReady=ok;
    if(!ok){
        notice=L"无法确认 Windows 图标状态，请检查资源管理器。";
        appendLog(notice);return false;
    }
    render();
    return !visible()||showing;
}
inline void change(bool grouped,bool hidden){
    if(busy||unreadable){
        if(unreadable)notice=L"分区配置无法读取，原有数据已保留。";
        return;
    }
    failStreak=0;nextRetry=0;
    bool oldGroup=organizer.enabled,oldHidden=organizer.hidden;
    if(!organizer.setState(grouped,hidden))return;
    // Both grouped states keep Explorer's icons hidden. Switching between
    // them needs no cross-process COM call during a desktop double-click.
    bool local=oldGroup&&grouped&&initialized&&active&&viewReady&&!locked;
    if(local)render();
    if(local?(!viewReady||(visible()&&!showing)):!reconcile()){
        organizer.setState(oldGroup,oldHidden);
        reconcile();
    }
    paintCenter();
}
inline void raw(LPARAM lp){
    if(!active||!initialized||locked||busy||stopping||inMenu||gesture.busy()){
        clicks.reset();return;
    }
    RAWINPUT record{};UINT size=sizeof(record);
    if(GetRawInputData(reinterpret_cast<HRAWINPUT>(lp),RID_INPUT,&record,&size,sizeof(RAWINPUTHEADER))!=sizeof(record)||
       record.header.dwType!=RIM_TYPEMOUSE)return;
    const auto flags=record.data.mouse.usButtonFlags;
    if(!flags&&!clicks.pressed)return;
    if(flags&~(RI_MOUSE_LEFT_BUTTON_DOWN|RI_MOUSE_LEFT_BUTTON_UP)){clicks.reset();return;}
    POINT p{};GetCursorPos(&p);
    if(flags&RI_MOUSE_LEFT_BUTTON_DOWN)clicks.begin(p,blank(p));
    clicks.motion(p);
    if((flags&RI_MOUSE_LEFT_BUTTON_UP)&&clicks.pressed&&clicks.release(p,DWORD(GetMessageTime()),blank(p)))
        change(organizer.enabled,!organizer.hidden);
}
inline void load(){
    unreadable=!organizer.read();
    if(unreadable){notice=L"桌面分区配置不可读，已保留原文件。";return;}
    if(!testing&&!exists(organizerPath()))DesktopView::read(organizer.hidden);
    if(!testing)DesktopItems::watch();
}
inline void enter(){
    if(testing||unreadable||initialized)return;
    initialized=true;failStreak=0;nextRetry=0;
    if(!listen(true))notice=L"双击显隐不可用，可在桌面收纳中切换。";
    SetTimer(host,watchTimer,1000,nullptr);
    reconcile();
}
inline void leave(){
    closeDrawer();
    if(initialized)listen(false);
    KillTimer(host,watchTimer);initialized=false;showing=false;viewReady=false;
    closeZones();
    DesktopItems::icons.releaseIdle();
}
inline void stop(){
    leave();
    DesktopItems::unwatch();
    DesktopItems::icons.stop();
}
inline void redrawIcons(){
    if(drawerWindow)drawer_ui::redraw();
    if(showing)ZoneUI::paintAll();
}
inline void tick(UINT_PTR id){
    if(id==filesTimer){
        KillTimer(host,filesTimer);
        if(organizer.loaded&&!organizer.refresh())appendLog(L"Desktop enumeration unavailable");
    }else if(id==iconsTimer){
        KillTimer(host,iconsTimer);
        if(DesktopItems::icons.collect())redrawIcons();
    }else if(id==watchTimer&&initialized&&!locked&&!busy){
        if(visible()&&showing)showing=syncZones(true);
        if((!viewReady||(visible()&&!showing))&&GetTickCount64()>=nextRetry)reconcile();
    }
}
}
