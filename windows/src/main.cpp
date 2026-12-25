#include "settings.hpp"
#include "startup.hpp"
#include "dock_input.hpp"
#include "desktop_control.hpp"

constexpr int showSettingsId=1,quitId=2;
UINT taskbarCreated=0;
HWINEVENTHOOK foregroundHook,visibilityHook,moveSizeHook,minimizeHook;
bool appbarBusy=false,probing=false,sandboxPreview=false;
bool probeDesktop=false,probeIconsHidden=false,probeCaptured=false;
constexpr UINT_PTR startupTimer=13,clampTimer=15;
HWND lastForeground=nullptr;
int startupRetries=0;
RECT originalWork{};
int originalFlags=0,probeStep=0,failedChecks=0,stableShows=0,traySamples=0;
void probeShell();
ULONGLONG trayDeadline=0;
void configureEdge(){
    int bottom=active?int(screen.bottom):int(dockRect.bottom)+px(8);
    int width=min(deskW(),max(px(480),int(dockRect.right-dockRect.left)));
    RECT rect{screen.left+(deskW()-width)/2,bottom-max(2,px(gesture.external?8:2)),screen.left+(deskW()+width)/2,bottom};
    if(!blocked&&!revealed&&!locked)moveTo(edge,rect);
}
void refreshLayout(){
    if(!bar||appbarBusy||stopping)return;
    appbarBusy=true;
    MONITORINFO mi{sizeof(mi)};
    GetMonitorInfoW(MonitorFromPoint({0,0},MONITOR_DEFAULTTOPRIMARY),&mi);
    screen=mi.rcMonitor;
    auto getDpi=(UINT(WINAPI*)(HWND))GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow");
    dpi=getDpi?max(1.f,getDpi(bar)/96.f):1;
    hideDock(true);
    if(blocked||locked){
        ShowWindow(bar,SW_HIDE);ShowWindow(edge,SW_HIDE);
    }else{
        barRect=active?appbar.reserve(screen,px(28)):screen;
        if(!active)barRect.bottom=barRect.top+px(28);
        moveTo(bar,barRect);paintBar();
        layoutDock();configureEdge();
    }
    appbarBusy=false;
    TrayIcons::syncState();
    DesktopControl::render();
}
void rehide(){
    ++TrayIcons::latest;
    revealed=false;KillTimer(host,taskTimer);
    if(active){
        setTrayFlags(session.number(L"flags",0)|ABS_AUTOHIDE);
        showTray(false);
    }
    TrayIcons::syncState();
    configureEdge();
}
void reveal(bool focus){
    if(!active){systemKeys('B');return;}
    if(revealed&&!focus){trayDeadline=GetTickCount64()+3000;return;}
    if(revealed){rehide();return;}
    hideDock(true);revealed=true;TrayIcons::syncState();ShowWindow(edge,SW_HIDE);
    setTrayFlags(session.number(L"flags",0)&~ABS_AUTOHIDE);
    showTray(true);trayDeadline=GetTickCount64()+3000;
    SetTimer(host,taskTimer,240,nullptr);
    if(focus&&!probing)systemKeys('B');
}
void monitorTray(){
    if(!revealed)return;
    if(probing&&GetTickCount64()+2500>trayDeadline){
        ++traySamples;if(IsWindowVisible(tray()))++stableShows;
    }
    if(!IsWindowVisible(tray()))showTray(true);
    POINT p{};GetCursorPos(&p);
    HWND w=WindowFromPoint(p);
    auto c=classOf(GetAncestor(w,GA_ROOT));
    GUITHREADINFO g{sizeof(g)};
    bool menu=GetGUIThreadInfo(0,&g)&&(g.flags&(GUI_INMENUMODE|GUI_POPUPMENUMODE));
    if(!probing&&(inside(tray(),p,8)||c.find(L"NotifyIconOverflow")!=wstring::npos||
       c.find(L"Overflow")!=wstring::npos||c==L"#32768"||menu))trayDeadline=GetTickCount64()+800;
    if(GetTickCount64()>trayDeadline)rehide();
}
bool leave(){
    ++TrayIcons::latest;
    KillTimer(host,taskTimer);revealed=false;
    DesktopControl::leave();
    active=false;appbar.remove();
    bool result=recoverTray();
    if(result)recovery.stop();
    if(!testing&&before.number(L"cursor",0))result=applyCursor(true)&&result;
    refreshLayout();
    return result;
}
void clampOpenWindowsBelowBar();
bool enter(){
    if(testing||!tray()||!IsWindowVisible(tray())||!IsWindowVisible(bar)||!IsWindowVisible(edge)||!recovery.start())return false;
    active=true;
    setTrayFlags(session.number(L"flags",0)|ABS_AUTOHIDE);
    showTray(false);refreshLayout();
    if(!appbar.registered||!IsWindowVisible(bar)||!IsWindowVisible(edge)||!(trayFlags()&ABS_AUTOHIDE)){
        leave();return false;
    }
    clampOpenWindowsBelowBar();
    if(!probing)DesktopControl::enter();
    return true;
}
void syncLock(){
    bool ok=opt.lock?background.start(opt.dark?L"dark":L"light",opt.walls[opt.dark]):background.start(L"restore");
    if(!ok)notice=L"锁屏辅助程序不可用";
}
void applyMode(){
    opt.save();
    if(active){
        bool wall=changeWallpaper(false);
        notice=wall?L"已更新桌面主题":L"壁纸无法安全替换，已保留系统壁纸";
        syncLock();
    }
    paintBar();
    if(IsWindowVisible(dock))paintDock();
}
bool restoreDesktop(){
    if(testing)return true;
    bool ok=changeWallpaper(true);
    if(exists(stateDir+L"\\lock.ini")){
        if(!background.start(L"restore")||background.poll(true)||exists(stateDir+L"\\lock.ini"))ok=false;
    }
    if(ok&&!before.number(L"cursor",0))before.erase();
    return ok;
}
void shutdown(bool restore){
    if(stopping)return;
    stopping=true;
    hideDock(true);
    bool ok=leave();
    if(restore&&!testing)ok=setDesktopIntent(false)&&ok;
    if(background.process&&background.poll(true))ok=false;
    if(restore)ok=restoreDesktop()&&ok;
    if(!ok&&!testing)MessageBoxW(nullptr,L"部分还原操作未能确认，请查看备份目录中的 aurora.log。原始备份仍然保留。",L"Aurora",MB_ICONWARNING);
    PostQuitMessage(ok?0:1);
}
void runAction(int id){
    notice.clear();
    if(id>=presetChoice&&id<presetChoice+3)opt.setPreset(id-presetChoice);
    else if(id>=nextPage&&id<nextPage+7){page=id-nextPage;}
    else if(id==toggleMode||id==selectMode||id==selectMode+1){
        opt.dark=id==toggleMode?!opt.dark:bool(id-selectMode);applyMode();
    }else if(id>=selectAccent&&id<selectAccent+8){
        opt.accent=id-selectAccent;
        if(IsWindowVisible(dock))paintDock();
    }else if(id>=wallChoice&&id<wallChoice+10){
        auto file=gallery(id-wallChoice);
        if(exists(file)){opt.walls[opt.dark]=file;applyMode();}else notice=L"未找到此壁纸，请检查 media 目录";
    }else if(id>=tune&&id<tune+12){
        int index=(id-tune)/2;
        int* values[]={&opt.lightAlpha,&opt.darkAlpha,&opt.delay,&opt.animation,&opt.peekDelay,&opt.peekOpacity};
        int limits[]={100,100,2000,500,2000,100};
        int step=limits[index]==100?5:50;
        *values[index]=clamp(*values[index]+(id%2?step:-step),0,limits[index]);
    }else switch(id){
        case exitApp:shutdown(false);return;
        case restoreAll:shutdown(true);return;
        case applyDesktop:
            if(!active&&enter()){
                applyMode();
                if(!setDesktopIntent(true))notice=L"桌面已启用，开机自启动设置保存失败";
                if(opt.cursor&&!applyCursor(false))notice=L"指针加载失败，已保留系统指针";
            }else notice=L"接管失败，系统任务栏已保留";
            break;
        case leaveDesktop:
            if(!setDesktopIntent(false))notice=L"未能取消开机自启动";
            if(!leave())notice=L"请检查任务栏和桌面图标，必要时使用紧急恢复";
            break;
        case toggleStartup:
            opt.autostart=!opt.autostart;
            if(!syncStartup()){
                opt.autostart=!opt.autostart;
                notice=L"开机自启动更新失败，请检查权限或程序路径";
            }
            break;
        case closeSettings:if(sandboxPreview){shutdown(false);return;}ShowWindow(center,SW_HIDE);thumbnails.clear();return;
        case minimizeSettings:ShowWindow(center,SW_MINIMIZE);return;
        case zoomSettings:maximized=!maximized;ShowWindow(center,SW_HIDE);showCenter(page);return;
        case toggleLogo:opt.logo=!opt.logo;TrayIcons::syncState();break;
        case toggleOrganizer:DesktopControl::change(!organizer.enabled,organizer.hidden);break;
        case toggleDesktopIcons:DesktopControl::change(organizer.enabled,!organizer.hidden);break;
        case openDrawer:DesktopControl::showDrawer();return;
        case togglePeek:opt.peek=!opt.peek;break;
        case togglePreviews:opt.previews=!opt.previews;break;
        case toggleCursor:
            opt.cursor=!opt.cursor;
            if(active&&!applyCursor(!opt.cursor))notice=L"指针更新失败";
            break;
        case toggleLock:opt.lock=!opt.lock;if(active)syncLock();break;
        case openFolder:openItem(stateDir);break;
        case openLock:openItem(L"ms-settings:lockscreen");break;
        case showTrayCmd:reveal();break;
        case openStart:systemKeys(0);break;
        case pickWall:{
            auto file=chooseFile(false);
            if(!file.empty()){thumbnails.clear();opt.walls[opt.dark]=file;applyMode();}
            break;
        }
        case pinFile:{
            auto file=chooseFile(true);
            Launcher launcher;
            if(!file.empty()){
                if(!launcherFromFile(file,launcher))notice=L"请选择应用程序或应用快捷方式";
                else if(opt.indexOf(launcher)<0)tryPin(launcher,int(opt.pins.size()));
            }
            hideDock(true);
            break;
        }
        case setCity:DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),center,cityDialog,0);break;
        case refreshCity:updateWeather(true);break;
        default:if(id>=1&&id<=7)showCenter(id-1);break;
    }
    if(id==toggleMode||id==selectMode||id==selectMode+1||(id>=selectAccent&&id<selectAccent+8)){
        invalidateZones();DesktopControl::render();
    }
    opt.save();paintBar();paintCenter();
}
void menu(HWND owner,vector<pair<int,wstring>> choices){
    POINT p{};GetCursorPos(&p);
    HMENU m=CreatePopupMenu();
    for(auto& v:choices){
        if(v.first==0)AppendMenuW(m,MF_SEPARATOR,0,nullptr);
        else AppendMenuW(m,v.first<0?MF_GRAYED:MF_STRING,UINT_PTR(v.first),v.second.c_str());
    }
    inMenu=true;
    SetForegroundWindow(owner);
    int id=TrackPopupMenuEx(m,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,p.x,p.y,owner,nullptr);
    DestroyMenu(m);PostMessageW(owner,WM_NULL,0,0);inMenu=false;
    if(id>0)runAction(id);
    checkLeave();
}
void mainMenu(HWND owner){
    menu(owner,{{1,L"Aurora  ·  外观设置"},{toggleMode,opt.dark?L"切换到浅色":L"切换到深色"},{4,L"壁纸"},{3,L"Dock 与预览"},
        {7,L"桌面收纳"},{openDrawer,L"打开桌面抽屉"},
        {0,L""},{showTrayCmd,L"系统托盘"},{active?leaveDesktop:applyDesktop,active?L"返回预览":L"启用 Aurora 桌面"},
        {6,L"备份与恢复"},{exitApp,L"退出 Aurora"}});
}
void clickDock(int idx,bool right){
    if(idx<0||idx>=visibleApps+3)return;
    if(idx>=visibleApps){
        int tool=toolAt(idx);
        if(right){
            if(tool==Trash){
                trashFull=recycleBinFull();
                HMENU m=CreatePopupMenu();
                AppendMenuW(m,MF_STRING,1,L"打开回收站");
                AppendMenuW(m,trashFull?MF_STRING:MF_GRAYED,2,L"清空回收站");
                AppendMenuW(m,MF_SEPARATOR,0,nullptr);
                AppendMenuW(m,MF_STRING,3,L"Aurora  ·  外观设置");
                POINT p{};GetCursorPos(&p);inMenu=true;
                SetForegroundWindow(dock);
                int result=TrackPopupMenuEx(m,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,p.x,p.y,dock,nullptr);
                DestroyMenu(m);PostMessageW(dock,WM_NULL,0,0);inMenu=false;
                if(result==1)openItem(L"shell:RecycleBinFolder");
                else if(result==2&&trashFull){
                    SHEmptyRecycleBinW(dock,nullptr,0);
                    trashFull=recycleBinFull();
                    if(IsWindowVisible(dock))paintDock();
                }else if(result==3)showCenter();
                checkLeave();
                return;
            }
            mainMenu(dock);return;
        }
        if(tool==Preferences)showCenter();
        if(tool==Trash)openItem(L"shell:RecycleBinFolder");
        if(tool==Start)DesktopControl::showDrawer();
        return;
    }
    Group item=apps[groupStart+idx];
    if(right){
        HMENU m=CreatePopupMenu();
        bool canPin=item.pinnable();
        if(canPin)AppendMenuW(m,MF_STRING,1,item.fixed?L"从 Dock 取消固定":L"固定到 Dock");
        if(!item.path.empty())AppendMenuW(m,MF_STRING,2,(L"打开  "+item.name).c_str());
        for(size_t i=0;i<item.windows.size();i++)AppendMenuW(m,MF_STRING,10+i,caption(item.windows[i]).c_str());
        POINT p;GetCursorPos(&p);inMenu=true;
        SetForegroundWindow(dock);
        int result=TrackPopupMenuEx(m,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,p.x,p.y,dock,nullptr);
        inMenu=false;DestroyMenu(m);
        if(result==1&&canPin){
            if(item.fixed)unpin(item.launcher());
            else tryPin(item.launcher(),int(opt.pins.size()));
            hideDock(true);
        }else if(result==2)item.launch();
        else if(result>=10&&result-10<int(item.windows.size()))activateWindow(item.windows[result-10]);
        checkLeave();
    }else if(item.windows.empty()||!item.args.empty()||
             (item.fixed&&std::any_of(opt.pins.begin(),opt.pins.end(),[&](const Launcher& pin){
                 return !pin.args.empty()&&lower(pin.path)==lower(item.path);
             })))item.launch();
    else if(item.windows.size()>1&&opt.previews){dockHot=idx;showThumbs();}
    else {
        HWND w=item.windows[0];
        if(GetForegroundWindow()==w)ShowWindowAsync(w,SW_MINIMIZE);else activateWindow(w);
    }
}
void clampWindowBelowBar(HWND w){
    if(active&&!blocked&&!locked&&!stopping&&!testing&&!probing&&bar&&IsWindowVisible(bar))
        ensureBelowBar(w,screen,barRect,px(120));
}
void clampOpenWindowsBelowBar(){
    if(!active||blocked||locked||stopping||testing||probing||!bar||!IsWindowVisible(bar))return;
    EnumWindows([](HWND w,LPARAM)->BOOL{
        ensureBelowBar(w,screen,barRect,px(120));
        return TRUE;
    },0);
}
void ensureWorkArea(){
    if(!active||blocked||locked||stopping||appbarBusy||appbar.busy||!bar||!IsWindowVisible(bar)||!tray())return;
    RECT work=primaryWorkArea(screen);
    if(work.top>=barRect.bottom)return;
    RECT current=barRect;
    barRect=appbar.reserve(screen,px(28),true);
    if(!EqualRect(&current,&barRect)){
        moveTo(bar,barRect);paintBar();
        TrayIcons::syncState();DesktopControl::render();
    }
}
void syncFullscreen(){
    if(locked||stopping)return;
    bool full=fullscreen(GetForegroundWindow(),screen);
    if(full!=blocked){blocked=full;refreshLayout();}
}
void updateInputMethod(){
    if(!locked&&!blocked&&!stopping&&IsWindowVisible(bar)&&InputMethod::current.update())paintBar();
}
void onForeground(){
    HWND fg=GetForegroundWindow();
    bool full=fullscreen(fg,screen);
    if(full!=blocked){blocked=full;refreshLayout();}
    ensureWorkArea();
    if(active&&!blocked&&!locked&&!stopping&&bar&&IsWindowVisible(bar)){
        clampWindowBelowBar(fg);
        if(fg&&fg!=lastForeground){
            lastForeground=fg;
            SetTimer(host,clampTimer,160,nullptr);
        }
    }
    updateInputMethod();
    if(active&&!locked&&bool(IsWindowVisible(tray()))!=revealed)showTray(revealed);
}
void CALLBACK onSystemEvent(HWINEVENTHOOK,DWORD event,HWND w,LONG id,LONG idChild,DWORD,DWORD){
    if(!w||stopping||id!=OBJID_WINDOW||idChild!=CHILDID_SELF)return;
    if(event==EVENT_SYSTEM_FOREGROUND||event==EVENT_SYSTEM_MOVESIZEEND||
       event==EVENT_SYSTEM_MINIMIZESTART||event==EVENT_SYSTEM_MINIMIZEEND){
        PostMessageW(host,msgRefresh,0,0);
        return;
    }
    if(active&&!locked){
        if((event==EVENT_OBJECT_SHOW||event==EVENT_OBJECT_HIDE)&&w==tray()){
            PostMessageW(host,msgRefresh,0,0);
            return;
        }
        if(event==EVENT_OBJECT_SHOW&&!blocked&&!GetWindow(w,GW_OWNER)){
            LONG_PTR st=GetWindowLongPtrW(w,GWL_STYLE);
            if(!(st&WS_CHILD)&&((st&WS_CAPTION)==WS_CAPTION||(st&(WS_MINIMIZEBOX|WS_MAXIMIZEBOX))))
                PostMessageW(host,msgClamp,0,reinterpret_cast<LPARAM>(w));
        }
    }
}
void tick(UINT_PTR id){
    switch(id){
        case InputMethod::timer:syncFullscreen();updateInputMethod();break;
        case clampTimer:
            KillTimer(host,clampTimer);
            clampWindowBelowBar(GetForegroundWindow());
            break;
        case startupTimer:
            if(!active&&startupRequested()&&!IsWindowVisible(center)){
                // Explorer can still be starting when Windows processes the Run entry.
                if((!IsWindowVisible(tray())||locked||blocked)&&++startupRetries<60)break;
                runAction(applyDesktop);
                if(!active)appendLog(L"Login activation unavailable. "+notice);
            }
            KillTimer(host,startupTimer);
            break;
        case clockTimer:
            if(!locked){
                auto old=status;status.update();
                static wstring last;
                auto time=nowText();
                if(time!=last||old.online!=status.online||old.volume!=status.volume||old.muted!=status.muted||
                   old.battery!=status.battery||old.charging!=status.charging){last=time;paintBar();}
                updateWeather();onForeground();
            }
            break;
        case workerTimer:{
            bool weatherBusy=weather.poll(),lockBusy=background.poll();
            if(!weatherBusy&&!lockBusy)KillTimer(host,workerTimer);
            paintBar();paintCenter();break;
        }
        case animateTimer:animateDock();break;
        case previewAnimTimer:animatePreview();break;
        case hideTimer:{
            KillTimer(host,hideTimer);
            POINT p{};GetCursorPos(&p);
            if(!inMenu&&!gesture.busy()&&!inside(dock,p)&&!inside(popup,p)&&!inside(edge,p))hideDock();
            break;
        }
        case previewTimer:previewIfHovered();break;
        case peekTimer:peekIfHovered();break;
        case dragTimer:dragTick();break;
        case gapTimer:animateGap();break;
        case dropLeaveTimer:KillTimer(host,dropLeaveTimer);endExternal();break;
        case taskTimer:monitorTray();break;
        case testTimer:if(probing)probeShell();else shutdown(false);break;
        default:DesktopControl::tick(id);break;
    }
}
LRESULT CALLBACK procedure(HWND w,UINT message,WPARAM wp,LPARAM lp){
    const int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
    if(message==WM_CREATE)return 0;
    if(TrayIcons::message(w,message,wp,lp))return 0;
    if(w==host&&host){
        switch(message){
            case WM_INPUT:DesktopControl::raw(lp);return DefWindowProcW(w,message,wp,lp);
            case msgOrganizer:DesktopControl::render();paintCenter();return 0;
            case msgDeskIcon:
                if(lp)DesktopControl::redrawIcons();
                else SetTimer(host,DesktopControl::iconsTimer,55,nullptr);
                return 0;
            case msgDeskFiles:
                DesktopItems::event(wp,lp);
                SetTimer(host,DesktopControl::filesTimer,120,nullptr);return 0;
            case WM_TIMER:tick(wp);return 0;
            case msgQuit:case WM_CLOSE:shutdown(false);return 0;
            case msgRestore:shutdown(true);return 0;
            case msgSettings:showCenter();return 0;
            case msgRefresh:onForeground();return 0;
            case msgClamp:clampWindowBelowBar(reinterpret_cast<HWND>(lp));return 0;
            case WM_HOTKEY:if(wp==quitId)shutdown(false);else showCenter();return 0;
            case WM_POWERBROADCAST:
                if(wp==PBT_APMRESUMEAUTOMATIC)refreshLayout();
                status.update();paintBar();return TRUE;
            case WM_WTSSESSION_CHANGE:
                if(wp==WTS_SESSION_LOCK||wp==WTS_SESSION_UNLOCK){
                    locked=wp==WTS_SESSION_LOCK;
                    if(!locked){status.update();updateWeather();onForeground();DesktopControl::reconcile();}
                    refreshLayout();
                }return 0;
            case WM_DISPLAYCHANGE:refreshLayout();return 0;
            case WM_ENDSESSION:if(wp)shutdown(false);return 0;
        }
        if(taskbarCreated&&message==taskbarCreated){
            if(TrayIcons::ignoreSelfBroadcast())return 0;
            appbar.registered=false;appbar.committed={};
            TrayIcons::explorerRestarted();
            if(!testing&&!probing){
                DesktopItems::watch();
                if(organizer.loaded)organizer.refresh();
                DesktopControl::reconcile();
            }
            if(active&&!revealed){setTrayFlags(session.number(L"flags",0)|ABS_AUTOHIDE);showTray(false);}
            refreshLayout();return 0;
        }
    }
    if(w==bar&&bar){
        if(message==appbar.callback&&!stopping){
            if(wp==ABN_FULLSCREENAPP){
                PostMessageW(host,msgRefresh,0,0);
                return 0;
            }
            if(wp==ABN_POSCHANGED&&!appbarBusy&&!appbar.busy&&active){
                RECT current=barRect;barRect=appbar.reserve(screen,px(28));
                if(!EqualRect(&current,&barRect)){moveTo(bar,barRect,!blocked&&!locked);paintBar();}
                return 0;
            }
        }
        switch(message){
            case WM_RBUTTONUP:
                switch(barHit(x)){
                    case 4:openItem(L"ms-settings:network-status");break;
                    case 6:openItem(L"ms-settings:sound");break;
                    case 7:openItem(L"ms-settings:powersleep");break;
                    case InputMethod::hit:openItem(L"ms-settings:regionlanguage");break;
                    default:mainMenu(w);break;
                }
                return 0;
            case WM_MBUTTONUP:
                if(barHit(x)==6&&status.audioLevel(0,true))paintBar();
                return 0;
            case WM_MOUSEWHEEL:{
                POINT pointer{x,y};ScreenToClient(bar,&pointer);
                if(barHit(pointer.x)!=6)return 0;
                static int delta=0;
                delta+=GET_WHEEL_DELTA_WPARAM(wp);
                int steps=delta/WHEEL_DELTA;delta%=WHEEL_DELTA;
                if(steps&&status.audioLevel(steps))paintBar();
                return 0;
            }
            case WM_MOUSEMOVE:if(barHot!=barHit(x)){barHot=barHit(x);paintBar();}track(w);return 0;
            case WM_MOUSELEAVE:barHot=-1;paintBar();return 0;
            case WM_LBUTTONUP:
                switch(barHit(x)){
                    case 0:systemKeys(0);break;
                    case 1:systemKeys('N');break;
                    case 2:showCenter(1);break;
                    case 3:reveal();break;
                    case 4:case 6:case 7:systemKeys('A');break;
                    case InputMethod::hit:systemKeys(VK_SPACE);break;
                    default:showCenter();break;
                }return 0;
            case WM_DPICHANGED:if(!appbarBusy)refreshLayout();return 0;
        }
    }
    if(w==edge&&edge&&message==WM_MOUSEMOVE){
        track(w);showDock();
        if(!gesture.busy()&&(dockHot>=0||IsWindowVisible(popup))){
            dockHot=-1;closeThumbs();paintDock();
        }
        return 0;
    }
    if(w==dock&&dock){
        POINT p{x,y};ClientToScreen(dock,&p);
        if(message==WM_MOUSEMOVE){
            track(w);KillTimer(host,hideTimer);
            if(hiding)showDock();
            if(gesture.down>=0)moveDockPress(p);else hoverDock(p);
            return 0;
        }
        if(message==WM_LBUTTONDOWN){pressDock(p);return 0;}
        if(message==WM_LBUTTONUP){releaseDock(p);return 0;}
        if((message==WM_CAPTURECHANGED||message==WM_CANCELMODE)&&gesture.down>=0){
            cancelGesture();reloadDock();return 0;
        }
        if(message==WM_MOUSEWHEEL&&!gesture.busy()){
            groupStart+=GET_WHEEL_DELTA_WPARAM(wp)>0?-1:1;
            closeThumbs();layoutDock();dockHot=-1;paintDock();return 0;
        }
        if(message==WM_RBUTTONUP&&!gesture.busy()){
            clickDock(dockPoint(p),true);return 0;
        }
    }
    if(w==popup&&popup){
        if(message==WM_PAINT){PAINTSTRUCT paint{};HDC dc=BeginPaint(w,&paint);paintPreview(dc);EndPaint(w,&paint);return 0;}
        if(message==WM_MOUSEMOVE){
            track(w);KillTimer(host,hideTimer);
            int hit=-1;
            for(int i=0;i<int(windows.size());i++)if(PtInRect(&windows[i].box,{x,y}))hit=i;
            if(hit!=thumbHot){
                thumbHot=hit;endPeek();InvalidateRect(w,nullptr,FALSE);
                if(hit>=0)SetTimer(host,peekTimer,max(1,opt.peekDelay),nullptr);
            }
            return 0;
        }
        if(message==WM_LBUTTONUP&&thumbHot>=0&&thumbHot<int(windows.size())){
            HWND target=windows[thumbHot].source;hideDock(true);activateWindow(target);return 0;
        }
    }
    if((w==popup||w==dock||w==edge)&&message==WM_MOUSELEAVE){
        if(w==dock){
            KillTimer(host,previewTimer);
            if(!IsWindowVisible(popup)&&dockHot>=0){dockHot=-1;if(IsWindowVisible(dock))paintDock();}
        }
        if(w==popup){endPeek();thumbHot=-1;InvalidateRect(w,nullptr,FALSE);}
        checkLeave();return 0;
    }
    if(w==center&&center){
        static int pressed=-1;
        switch(message){
            case WM_CLOSE:runAction(closeSettings);return 0;
            case WM_ACTIVATE:centerActive=LOWORD(wp)!=WA_INACTIVE;paintCenter();break;
            case WM_KEYDOWN:
                if(wp==VK_ESCAPE)runAction(closeSettings);
                if(wp==VK_LEFT||wp==VK_RIGHT){page=(page+(wp==VK_LEFT?6:1))%7;paintCenter();}
                return 0;
            case WM_MOUSEMOVE:{
                int id=hitCenter(x,y);
                if(id!=hot){hot=id;paintCenter();}
                SetCursor(LoadCursorW(nullptr,id==-1?IDC_ARROW:IDC_HAND));track(w);return 0;
            }
            case WM_NCMOUSEMOVE:{
                int id=wp==HTMAXBUTTON?zoomSettings:-1;
                if(id!=hot){hot=id;paintCenter();}
                TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE|TME_NONCLIENT,w,0};TrackMouseEvent(&t);return 0;
            }
            case WM_MOUSELEAVE:
            case WM_NCMOUSELEAVE:if(hot!=-1){hot=-1;paintCenter();}return 0;
            case WM_LBUTTONDOWN:
                pressed=hitCenter(x,y);
                if(pressed<0&&y<40*centerScale)SendMessageW(w,WM_NCLBUTTONDOWN,HTCAPTION,0);
                return 0;
            case WM_LBUTTONUP:{
                int id=hitCenter(x,y),down=pressed;pressed=-1;
                if(id>0&&id==down)runAction(id);
                return 0;
            }
            case WM_NCHITTEST:{
                POINT p{x,y};ScreenToClient(w,&p);
                if(hitCenter(p.x,p.y)==zoomSettings)return HTMAXBUTTON;
                return HTCLIENT;
            }
            case WM_NCLBUTTONDOWN:if(wp==HTMAXBUTTON){pressed=-1;runAction(zoomSettings);return 0;}break;
            case WM_DPICHANGED:if(!IsIconic(w)&&IsWindowVisible(w))paintCenter();return 0;
        }
    }
    if(message==WM_MOUSEACTIVATE&&w!=center)return MA_NOACTIVATE;
    if(message==WM_CLOSE&&w!=host&&host){showCenter(5);return 0;}
    return DefWindowProcW(w,message,wp,lp);
}

HWND surface(const wchar_t* title,DWORD ex){
    return CreateWindowExW(ex|(measuring?WS_EX_TRANSPARENT:WS_EX_TOPMOST),L"AuroraDesktop.Visual.1",title,WS_POPUP,0,0,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
}
bool startWindows(){
    WNDCLASSEXW wc{};
    wc.cbSize=sizeof(wc);wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=procedure;
    setAppIcons(wc);
    wc.lpszClassName=testing?L"AuroraDesktop.Checks.1":hostClass;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if(!RegisterClassExW(&wc))return false;
    host=CreateWindowExW(WS_EX_TOOLWINDOW,wc.lpszClassName,L"Aurora Desktop",WS_POPUP,0,0,1,1,nullptr,nullptr,wc.hInstance,nullptr);
    wc.lpszClassName=L"AuroraDesktop.Visual.1";
    if(!RegisterClassExW(&wc))return false;
    constexpr DWORD non=WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE;
    bar=surface(L"Aurora Panel",non|WS_EX_LAYERED);appbar.hwnd=bar;
    edge=surface(L"Aurora Edge",non|WS_EX_LAYERED);
    SetLayeredWindowAttributes(edge,0,1,LWA_ALPHA);
    dock=surface(L"Aurora Dock",non|WS_EX_LAYERED);
    popup=surface(L"Aurora Previews",non);roundedWindow(popup);
    dim=surface(L"Aurora Background",non|WS_EX_LAYERED|WS_EX_TRANSPARENT);
    peek=surface(L"Aurora Peek",non|WS_EX_TRANSPARENT);roundedWindow(peek);
    center=CreateWindowExW(WS_EX_LAYERED|WS_EX_APPWINDOW,L"AuroraDesktop.Visual.1",sandboxPreview?L"Aurora v1.2.3 · 测试预览":L"Aurora · 外观设置",
        WS_POPUP|WS_MINIMIZEBOX|WS_MAXIMIZEBOX|WS_SYSMENU,0,0,cw,ch,nullptr,nullptr,wc.hInstance,nullptr);
    if(!host||!bar||!edge||!dock||!popup||!dim||!peek||!center)return false;
    taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
    status.update();
    if(!measuring&&!probing)registerDrops();
    return true;
}
void stopWindows(){
    KillTimer(host,InputMethod::timer);
    KillTimer(host,clampTimer);
    InputMethod::current.stop();
    TrayIcons::stop();
    DesktopControl::stop();
    revokeDrops();
    if(foregroundHook)UnhookWinEvent(foregroundHook);
    if(visibilityHook)UnhookWinEvent(visibilityHook);
    if(moveSizeHook)UnhookWinEvent(moveSizeHook);
    if(minimizeHook)UnhookWinEvent(minimizeHook);
    WTSUnRegisterSessionNotification(host);
    UnregisterHotKey(host,showSettingsId);UnregisterHotKey(host,quitId);
    for(auto h:{center,peek,dim,popup,dock,edge,bar,host})if(h)DestroyWindow(h);
}
// Opt-in integration tests. Never apply wallpaper, lock, cursor or weather.
// Always use the production recovery channel for actual Explorer operations.
RECT workArea(){
    MONITORINFO m{sizeof(m)};
    GetMonitorInfoW(MonitorFromPoint({0,0},MONITOR_DEFAULTTOPRIMARY),&m);
    return m.rcWork;
}
void probeShell(){
    auto checkShell=[](bool ok,const wstring& what){
        appendLog((ok?L"PASS ":L"FAIL ")+what);
        if(!ok)++failedChecks;
    };
    auto work=workArea();
    appendLog(L"Shell step "+to_wstring(probeStep)+L" flags="+to_wstring(trayFlags())+
        L" visible="+to_wstring(IsWindowVisible(tray()))+L" top="+to_wstring(work.top)+L" bottom="+to_wstring(work.bottom));
    switch(probeStep++){
        case 0:
            originalFlags=trayFlags();originalWork=work;
            if(!enter()){
                checkShell(false,L"bar, edge, guardian and auto-hide ready");
                probeStep=4;
            }
            break;
        case 1:
            checkShell(!IsWindowVisible(tray())&&IsWindowVisible(edge),L"taskbar hidden and edge ready");
            checkShell(work.top==barRect.bottom&&work.bottom==screen.bottom,L"AppBar work area");
            if(probeDesktop){
                probeCaptured=DesktopView::read(probeIconsHidden);
                checkShell(probeCaptured,L"desktop initial visibility accessible");
                checkShell(organizer.refresh(),L"Shell desktop catalog readable");
                if(probeCaptured){
                    // Never show icons that the user had explicitly hidden.
                    checkShell(DesktopView::apply(true),L"desktop icons hidden with recovery active");
                    checkShell(!DesktopControl::busy&&DesktopControl::listen(true),L"desktop raw input registration");
                    DesktopControl::listen(false);
                }
                appendLog(L"Live tray candidates: "+to_wstring(TrayIcons::icons.size()));
            }
            reveal();SetTimer(host,testTimer,2100,nullptr);break;
        case 2:
            checkShell(IsWindowVisible(tray())&&!(trayFlags()&ABS_AUTOHIDE),L"tray available");
            checkShell(stableShows==traySamples&&traySamples>=4,L"tray stable "+to_wstring(stableShows)+L"/"+to_wstring(traySamples));
            rehide();SetTimer(host,testTimer,950,nullptr);break;
        case 3:
            checkShell(!IsWindowVisible(tray()),L"taskbar hidden again");
            if(probeDesktop&&probeCaptured){
                bool hidden=false;
                checkShell(DesktopView::read(hidden)&&hidden,L"desktop visibility stable while tray hidden");
                checkShell(organizer.refresh(),L"Shell enumeration with hidden desktop");
            }
            checkShell(leave(),L"leave and restore");
            break;
        default:
            checkShell(EqualRect(&work,&originalWork)&&trayFlags()==originalFlags&&IsWindowVisible(tray()),L"original work area and taskbar");
            if(probeDesktop&&probeCaptured){
                bool hidden=false;
                checkShell(DesktopView::read(hidden)&&hidden==probeIconsHidden,L"original desktop visibility restored");
            }
            KillTimer(host,testTimer);
            shutdown(false);break;
    }
}
#include "dock_checks.hpp"
#include "organizer_checks.hpp"
int check(){
    int failures=0;
    auto expect=[&](bool ok,wstring name){appendLog((ok?L"PASS ":L"FAIL ")+name);if(!ok)failures++;};
    settings.erase();opt=Options{};opt.load();opt.dark=true;opt.delay=700;opt.save();opt=Options{};opt.load();
    expect(opt.dark&&opt.delay==700&&opt.walls[1]==gallery(5),L"UTF-16 preferences");
    opt.walls[0]=gallery(3);opt.walls[1]=gallery(9);opt.accent=7;opt.dark=false;opt.save();
    opt=Options{};opt.load();
    expect(!opt.dark&&opt.walls[0]==gallery(3)&&opt.walls[1]==gallery(9)&&opt.accent==7,L"paired wallpaper and accent restore");
    settings.set(L"delay",6000);opt.load();expect(opt.delay==2000,L"bounded configuration");
    settings.erase();opt=Options{};opt.load();
    expect(!groups().empty(),L"enumerate document windows");
    expect(!fullscreen(GetShellWindow(),{0,0,1600,900}),L"desktop excluded");
    const RECT fullScreen{0,0,2560,1440},topBar{0,0,2560,35};
    expect(!isFullscreenWindow(false,false,L"Chrome_WidgetWin_1",true,WS_OVERLAPPEDWINDOW|WS_MAXIMIZE,fullScreen,fullScreen),
           L"maximized captioned window excluded from fullscreen");
    expect(isFullscreenWindow(false,false,L"Chrome_WidgetWin_1",false,WS_POPUP|WS_VISIBLE,fullScreen,fullScreen),
           L"borderless fullscreen window detected");
    expect(!isFullscreenWindow(false,false,L"Chrome_WidgetWin_1",false,WS_POPUP|WS_VISIBLE,{-2560,-78,0,1362},fullScreen),
           L"secondary monitor fullscreen does not block primary bar");
    {
        RECT out{};bool resized=false;
        bool moved=clampedRectBelowBar({-7,0,1207,907},{0,0,1200,900},fullScreen,topBar,true,120,out,resized);
        expect(moved&&!resized&&out.left==-7&&out.top==35&&out.bottom==942,L"window overlapping top bar nudged below bar");
        moved=clampedRectBelowBar({100,0,1500,1447},{107,0,1493,1440},fullScreen,topBar,true,120,out,resized);
        expect(moved&&resized&&out.top==35&&out.bottom==1447,L"tall resizable window clamped to work area height");
        moved=clampedRectBelowBar({100,0,900,1440},{100,0,900,1440},fullScreen,topBar,false,120,out,resized);
        expect(moved&&!resized&&out.top==35&&out.bottom==1475,L"fixed-size dialog nudged without distorting height");
        expect(!clampedRectBelowBar({100,35,900,600},{100,35,900,600},fullScreen,topBar,true,120,out,resized),
               L"window already below top bar untouched");
        expect(!clampedRectBelowBar({-1800,0,-400,900},{-1800,0,-400,900},fullScreen,topBar,true,120,out,resized),
               L"secondary monitor window untouched by top bar clamp");
    }
    screen={0,0,1536,864};barRect={0,0,1536,28};dpi=1;
    status.online=true;status.battery=80;status.volume=30;
    for(int i=0;i<7;i++){
        page=i;opt.dark=(i%2==0);
        Canvas s(cw,ch,1);drawCenter(s);
        expect(s.png(stateDir+L"\\page"+to_wstring(i)+L".png")&&hitCenter(580,480)==applyDesktop,L"settings "+to_wstring(i));
    }
    opt.dark=false;
    apps={{L"explorer.exe",L"文件",{host,center},true},{L"msedge.exe",L"Edge",{bar},true},
      {L"notepad.exe",L"记事本",{},true},{L"wechat.exe",L"微信",{},true},{L"code.exe",L"Code",{},false}};
    layoutDock();
    Canvas c(dockRect.right-dockRect.left,70,1);drawDock(c);
    expect(c.png(stateDir+L"\\dock.png")&&dockHit(31,33)==0,L"dock paint and hit test");
    expect(c.present(dock,0,0),L"layered dock upload");
    checkInputBar(expect);
    InputMethod::current.label=L"中 拼";
    Canvas t(1536,28,1);drawBar(t);
    expect(t.png(stateDir+L"\\top.png")&&barHit(1520)==5&&barHit(1440)==7&&barHit(1424)==6&&
           barHit(1397)==4&&barHit(1360)==3&&barHit(1323)==InputMethod::hit&&barHit(768)==1,L"top bar paint and hit test");
    if(exists(media)){
        expect(applyCursor(false,true),L"14 Bibata cursor files loaded");
        for(int i=0;i<10;i++)expect(exists(gallery(i)),wstring(L"image ")+scenes[i]);
        for(int i=0;i<2;i++){
            opt.dark=i!=0;page=0;
            trashFull=i!=0;
            status.battery=i?22:86;status.charging=i==0;
            Canvas desktop(1536,864,1),panel(1536,28,1),tiles(c.width,70,1),window(cw,ch,1);
            drawBar(panel);drawDock(tiles);drawCenter(window);
            bool ok=desktop.photo(opt.walls[i],{0,0,1536,864})&&desktop.overlay(panel,0,0)&&
                desktop.overlay(tiles,(1536.f-c.width)/2,786);
            if(i)ok=ok&&desktop.overlay(window,(1536-cw)/2.f,(864-ch)/2.f-16);
            expect(ok&&desktop.png(stateDir+(i?L"\\dark.png":L"\\light.png")),L"render "+to_wstring(i));
        }
        trashFull=false;status.battery=80;status.charging=false;
        for(float s:{1.25f,1.5f,2.f}){
            dpi=centerScale=s;
            Canvas window(int(cw*s),int(ch*s),s);page=3;drawCenter(window);
            expect(window.end()&&hitCenter(px(80),px(180))==wallChoice&&hitCenter(px(590),px(480))==applyDesktop,
                L"scale "+to_wstring(int(100*s)));
        }
        dpi=centerScale=1;
    }
    Preview view{center};expect(registerPreview(popup,view,{0,0,180,100}),L"DWM thumbnail");
    if(view.thumb)DwmUnregisterThumbnail(view.thumb);
    auto focused=GetForegroundWindow();
    // Real DWM surfaces, outside the monitor, source windows owned by this test.
    auto saved=screen;screen={-16384,-16384,-14848,-15520};
    layoutDock();paintDock();placeDock(dockRect.top);dockHot=0;showThumbs();
    expect(windows.size()==2&&windows[0].thumb&&windows[1].thumb,L"grouped DWM previews");
    thumbHot=1;startPeek();
    expect(big&&GetForegroundWindow()==focused,L"Peek does not take focus");
    hideDock(true);screen=saved;
    expect(!big&&windows.empty()&&!IsWindowVisible(popup)&&!IsWindowVisible(dock),L"preview cleanup");
    expect(recovery.start(),L"isolated recovery watcher ready");
    expect(recoverTray()&&recoverTray()&&!session.number(L"active",1),L"repeat simulated restore");
    recovery.stop();session.erase();
    checkDockInput(expect);
    checkOrganizer(expect);
    checkZones(expect);
    checkDrawer(expect);
    TrayIcons::check(expect);
    settings.erase();return failures?2:0;
}
int runMain(){
    int argc=0;LPWSTR *args=CommandLineToArgvW(GetCommandLineW(),&argc);
    wstring mode=argc>1?args[1]:L"";DWORD pid=argc>2?DWORD(_wtoi(args[2])):0;
    LocalFree(args);
    measuring=mode==L"--measure";
    probeDesktop=mode==L"--probe-desktop";
    probing=mode==L"--probe-shell"||probeDesktop;
    bool test=mode==L"--selftest";
    bool fakeCrash=mode==L"--test-crash";
    sandboxPreview=mode==L"--test-preview";
    if(!paths(test||fakeCrash||mode==L"--test-guard"||measuring||sandboxPreview))return 2;
    if(testing)SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX);
    if(mode==L"--guard"||mode==L"--test-guard")return guardian(pid);
    if(fakeCrash){
        session.erase();
        if(!recovery.start())return 3;
        // Intentional abrupt exit only in a separate test state directory.
        ExitProcess(0);
    }
    HWND first=FindWindowW(hostClass,nullptr);
    if(probing&&(first||exists(session.path)||before.number(L"cursor",0)||!IsWindowVisible(tray())))return 6;
    if(mode==L"--probe-wall"){
        if(first||exists(session.path)||exists(before.path))return 6;
        auto original=getWallpaper();
        if(original.empty()||!exists(original))return 6;
        opt.walls[0]=gallery(0);opt.walls[1]=gallery(5);
        bool ok=true;
        for(int i=0;i<2;i++){
            opt.dark=i!=0;
            if(!changeWallpaper(false)){ok=false;break;}
            appendLog(opt.dark?L"PASS dark desktop":L"PASS light desktop");
        }
        bool restored=changeWallpaper(true)&&lower(original)==lower(getWallpaper());
        appendLog(restored?L"PASS desktop restored":L"FAIL desktop restore");
        if(restored)before.erase();
        return restored?(ok?0:6):7;
    }
    if(mode==L"--startup"){
        opt.load();
        if(first||!startupRequested())return 0;
    }
    if(!testing&&first){
        PostMessageW(first,mode==L"--restore"?msgRestore:mode==L"--quit"?msgQuit:msgSettings,0,0);return 0;
    }
    if(mode==L"--quit")return 0;
    if(!testing&&exists(session.path)&&!recoverTray())return 3;
    if(mode==L"--restore"){
        bool stopped=setDesktopIntent(false);
        bool ok=applyCursor(true)&&restoreDesktop()&&stopped;
        if(!ok)MessageBoxW(nullptr,L"有设置未能还原，已保留备份。",L"Aurora",MB_ICONWARNING);
        return ok?0:1;
    }
    if(!initDraw()||!startWindows())return 4;
    if(test){int result=check();stopWindows();return result;}
    opt.load();
    if(!testing&&!probing){
        DesktopControl::load();
        bool shortcut=RegisterHotKey(host,showSettingsId,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_F11)!=0;
        if(!RegisterHotKey(host,quitId,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_F12)||!shortcut)
            notice=L"部分快捷键被占用，右键顶栏可退出";
    }
    WTSRegisterSessionNotification(host,NOTIFY_FOR_THIS_SESSION);
    foregroundHook=SetWinEventHook(EVENT_SYSTEM_FOREGROUND,EVENT_SYSTEM_FOREGROUND,nullptr,onSystemEvent,0,0,WINEVENT_OUTOFCONTEXT);
    moveSizeHook=SetWinEventHook(EVENT_SYSTEM_MOVESIZEEND,EVENT_SYSTEM_MOVESIZEEND,nullptr,onSystemEvent,0,0,WINEVENT_OUTOFCONTEXT|WINEVENT_SKIPOWNPROCESS);
    minimizeHook=SetWinEventHook(EVENT_SYSTEM_MINIMIZESTART,EVENT_SYSTEM_MINIMIZEEND,nullptr,onSystemEvent,0,0,WINEVENT_OUTOFCONTEXT|WINEVENT_SKIPOWNPROCESS);
    visibilityHook=SetWinEventHook(EVENT_OBJECT_SHOW,EVENT_OBJECT_HIDE,nullptr,onSystemEvent,0,0,WINEVENT_OUTOFCONTEXT|WINEVENT_SKIPOWNPROCESS);
    SetTimer(host,clockTimer,15000,nullptr);
    if(!testing||sandboxPreview){
        InputMethod::current.start();
        SetTimer(host,InputMethod::timer,350,nullptr);
    }
    if((!testing&&!probing)||sandboxPreview||probeDesktop)TrayIcons::start();
    refreshLayout();onForeground();
    if(!probing)updateWeather();
    if(probing){
        SetTimer(host,testTimer,950,nullptr);
        probeShell();
    }else if(measuring){
        if(!recovery.start())return 5;
        apps=groups();layoutDock();paintDock();hideDock(true);
        SetTimer(host,testTimer,pid?pid*1000:1200000,nullptr);
    }else if(mode==L"--startup")SetTimer(host,startupTimer,500,nullptr);
    else if(mode==L"--apply"){runAction(applyDesktop);if(!active)showCenter(5);}
    else{
        showCenter();showDock();
        SetTimer(host,hideTimer,2500,nullptr);
    }
    MSG msg{};
    while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    stopWindows();return failedChecks?7:int(msg.wParam);
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR,int){
    if(FAILED(OleInitialize(nullptr)))return 4;
    int result=runMain();
    thumbnails.clear();writer.reset();d2d.reset();wic.reset();OleUninitialize();
    return result;
}
