#pragma once
#include "shell.hpp"
#include "draw.hpp"

constexpr UINT_PTR clockTimer=1,hideTimer=2,previewTimer=3,peekTimer=4,
    taskTimer=5,workerTimer=6,animateTimer=7,testTimer=8,previewAnimTimer=9;
HWND host,bar,dock,edge,popup,dim,peek,center;
RECT screen{},barRect{},dockRect{};
float dpi=1;
int px(float value){return int(std::round(value*dpi));}
int deskW(){return screen.right-screen.left;}
int deskH(){return screen.bottom-screen.top;}
bool active=false,locked=false,revealed=false,inMenu=false,blocked=false,stopping=false;
bool measuring=false,trashFull=false;
int dockHot=-1,thumbHot=-1,groupStart=0,thumbGroup=-1;
int barHot=-1;
constexpr UINT_PTR dragTimer=10,dropLeaveTimer=11,gapTimer=12;
struct DockGesture {
    int down=-1,source=-1,gap=-1;
    bool external=false,dragging=false,tool=false,remove=false;
    POINT origin{};
    bool busy()const{return down!=-1||external;}
} gesture;
vector<float> offsets;
bool appearing=false;
void cancelGesture();
void hoverDock(POINT p);
void configureEdge();
vector<Group> apps;
float slot=56;
int visibleApps=0;
wstring notice;
int page=0;
void paintCenter();
void showCenter(int which=0);
void runAction(int id);
void refreshLayout();
void closeThumbs();
void applyMode();
void hideDock(bool immediate=false);
void track(HWND w){
    TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,w,0};TrackMouseEvent(&t);
}
void moveTo(HWND w,RECT r,bool show=true){
    SetWindowPos(w,measuring?HWND_BOTTOM:HWND_TOPMOST,r.left,r.top,r.right-r.left,r.bottom-r.top,
        SWP_NOACTIVATE|(show?SWP_SHOWWINDOW:0));
}
void roundedWindow(HWND w){
    DWORD mode=2;DwmSetWindowAttribute(w,33,&mode,sizeof(mode));
}
wstring nowText(){
    SYSTEMTIME time;GetLocalTime(&time);
    const wchar_t* days=L"日一二三四五六";
    wchar_t out[96]{};
    swprintf(out,96,L"%d月%d日  星期%lc  %02d:%02d",time.wMonth,time.wDay,days[time.wDayOfWeek],time.wHour,time.wMinute);
    return out;
}
struct SystemState {
    int volume=-1,battery=-1;bool muted=false,online=false,charging=false;
    bool audioLevel(int steps=0,bool toggle=false){
        Com<IMMDeviceEnumerator> audio;
        Com<IMMDevice> output;
        Com<IAudioEndpointVolume> vol;
        float level=0;BOOL mute=FALSE;
        if(FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(audio.put())))||
           FAILED(audio->GetDefaultAudioEndpoint(eRender,eConsole,output.put()))||
           FAILED(output->Activate(__uuidof(IAudioEndpointVolume),CLSCTX_ALL,nullptr,(void**)vol.put()))||
           FAILED(vol->GetMasterVolumeLevelScalar(&level))||FAILED(vol->GetMute(&mute)))return false;
        if(!testing&&steps){
            level=clamp(level+steps*.02f,0.f,1.f);
            if(FAILED(vol->SetMasterVolumeLevelScalar(level,nullptr)))return false;
        }
        if(!testing&&toggle){
            mute=!mute;
            if(FAILED(vol->SetMute(mute,nullptr)))return false;
        }
        muted=mute;volume=int(std::lround(level*100));
        return true;
    }
    void update(){
        SYSTEM_POWER_STATUS p{};
        if(GetSystemPowerStatus(&p)){
            battery=(p.BatteryFlag==128||p.BatteryLifePercent>100)?-1:int(p.BatteryLifePercent);
            charging=p.ACLineStatus==1;
        }
        DWORD n=0;
        if(GetIfTable(nullptr,&n,FALSE)==ERROR_INSUFFICIENT_BUFFER){
            vector<BYTE> buf(n);auto table=(MIB_IFTABLE*)buf.data();
            online=false;
            if(GetIfTable(table,&n,FALSE)==NO_ERROR)for(DWORD i=0;i<table->dwNumEntries;i++){
                auto& row=table->table[i];
                if(row.dwType!=24&&row.dwOperStatus==5){online=true;break;}
            }
        }
        if(!audioLevel())volume=-1;
    }
} status;
struct Job {
    HANDLE process=nullptr;
    wstring action,queued,argument;
    ~Job(){if(process)CloseHandle(process);}
    bool start(wstring type,wstring value=L""){
        if(testing||value.find(L'"')!=wstring::npos)return false;
        if(process){queued=type;argument=value;return true;}
        wstring path=folder+L"\\AuroraHelper.exe";
        wstring cmd=L"\""+path+L"\" "+type+L" \""+value+L"\"";
        STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
        if(!CreateProcessW(path.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,folder.c_str(),&si,&pi))return false;
        CloseHandle(pi.hThread);process=pi.hProcess;action=type;
        SetTimer(host,workerTimer,400,nullptr);return true;
    }
    bool poll(bool finish=false){
        if(!process)return false;
        if(WaitForSingleObject(process,finish?30000:0)!=WAIT_OBJECT_0)return true;
        DWORD code=0;GetExitCodeProcess(process,&code);
        CloseHandle(process);process=nullptr;
        if(code){
            Ini notes;notes.init(L"status");
            notice=action==L"weather"?L"天气更新失败，保留缓存":L"锁屏未同步，已保留 Windows 设置";
            appendLog(notice+L"  "+notes.get(action==L"weather"?L"weather":L"lock"));
        }else if(action!=L"weather")notice=action==L"restore"?L"锁屏还原流程已完成":L"锁屏背景已更新";
        if(!queued.empty()){
            wstring next=queued;queued.clear();start(next,argument);
            if(finish)return poll(true);
        }
        return process!=nullptr;
    }
} weather,background;
void updateWeather(bool force=false){
    if(locked||testing||weather.process||cache.get(L"city").empty())return;
    static time_t nextRetry=0;
    time_t now=std::time(nullptr);
    if(force||(now>=nextRetry&&now-cache.number(L"updated",0)>=1800)){
        nextRetry=now+1800;
        if(!weather.start(L"weather"))notice=L"找不到天气辅助程序";
    }
}
void drawWindowsLogo(Canvas& c,float cx,float cy){
    constexpr float pane=6.6f,gap=1.6f,total=pane*2+gap;
    float x=cx-total/2,y=cy-total/2;
    for(int r=0;r<2;r++)for(int k=0;k<2;k++){
        float px=x+k*(pane+gap),py=y+r*(pane+gap);
        c.round({px,py+0.8f,pane,pane},1.f,0x000000,.28f);
        c.round({px,py,pane,pane},1.f,0xffffff,1.f);
    }
}
void drawWeatherIcon(Canvas& c,const wstring& brief,float x,float h){
    if(brief.empty()||brief[0]==L'多'||brief[0]==L'阴'){c.glyph(0xe753,{x,0,22,h},15,0xffffff);return;}
    if(brief[0]==L'晴'){c.glyph(0xe706,{x,0,22,h},15,0xffffff);return;}
    if(brief[0]==L'雷'){c.glyph(0xe945,{x,0,22,h},14,0xffffff);return;}
    float cx=x+11.f,cy=h/2.f;
    if(brief[0]==L'雪'){
        auto ink=c.ink(0xffffff,1.f);
        constexpr float pi=3.14159265f,rad=5.8f,branch=2.2f,arm=3.5f;
        for(int i=0;i<6;i++){
            float a=i*pi/3.f,ca=std::cos(a),sa=std::sin(a);
            c.rt->DrawLine(Point2F(cx,cy),Point2F(cx+ca*rad,cy+sa*rad),ink,1.25f);
            float bx=cx+ca*arm,by=cy+sa*arm;
            for(float d:{-0.65f,0.65f})
                c.rt->DrawLine(Point2F(bx,by),Point2F(bx+std::cos(a+d)*branch,by+std::sin(a+d)*branch),ink,1.05f);
        }
        return;
    }
    if(brief[0]==L'雨'){
        c.glyph(0xe753,{x,-2.6f,22,h},13.5f,0xffffff);
        auto ink=c.ink(0xffffff,.95f);
        for(int i=-1;i<=1;i++){
            float rx=cx+i*3.6f,ry=cy+3.5f;
            c.rt->DrawLine(Point2F(rx+0.6f,ry),Point2F(rx-0.8f,ry+3.4f),ink,1.25f);
        }
        return;
    }
    if(brief[0]==L'雾'){
        c.round({cx-6.f,cy-4.f,10.5f,1.5f},.75f,0xffffff,.92f);
        c.round({cx-4.5f,cy-0.75f,11.f,1.5f},.75f,0xffffff,1.f);
        c.round({cx-6.f,cy+2.5f,9.5f,1.5f},.75f,0xffffff,.88f);
        return;
    }
    c.glyph(0xe753,{x,0,22,h},15,0xffffff);
}
void drawBattery(Canvas& c,float x,float cy,int pct,bool charging){
    constexpr float bw=22.f,bh=12.f;
    float top=cy-bh/2.f;
    int level=clamp(pct,0,100);
    c.round({x+0.5f,top+0.5f,bw-1.f,bh-1.f},3.2f,0x000000,.28f);
    float maxW=bw-4.4f,fillW=level>0?max(2.2f,maxW*level/100.f):0.f;
    unsigned fill=charging||level>30?0x34c759:level>15?0xffcc00:0xff453a;
    if(fillW>0)c.round({x+2.2f,top+2.2f,fillW,bh-4.4f},1.7f,fill,1.f);
    c.round({x+0.5f,top+0.5f,bw-1.f,bh-1.f},3.2f,0xffffff,.85f,1.15f);
    c.round({x+bw+0.8f,cy-2.3f,1.8f,4.6f},.9f,0xffffff,.75f);
    if(charging){
        Com<ID2D1PathGeometry> bolt;
        Com<ID2D1GeometrySink> sink;
        if(SUCCEEDED(d2d->CreatePathGeometry(bolt.put()))&&SUCCEEDED(bolt->Open(sink.put()))){
            float cx=x+bw/2.f;
            sink->BeginFigure(Point2F(cx+1.0f,cy-4.6f),D2D1_FIGURE_BEGIN_FILLED);
            D2D1_POINT_2F pts[]={{cx-3.0f,cy+0.4f},{cx-0.2f,cy+0.4f},{cx-1.0f,cy+4.6f},{cx+3.0f,cy-0.4f},{cx+0.2f,cy-0.4f}};
            sink->AddLines(pts,5);
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            if(SUCCEEDED(sink->Close())){
                c.rt->DrawGeometry(bolt,c.ink(0x000000,.45f),1.4f);
                c.rt->FillGeometry(bolt,c.ink(0xffffff,1.f));
            }
        }
    }
}
#include "tray_icons.hpp"
#include "input_method.hpp"
struct BarLayout {
    float statusLeft,trayLeft,inputLeft;
    bool weather;
    BarLayout(float width,bool battery):
        statusLeft(width-(battery?154.f:89.f)),trayLeft(statusLeft-36.f),
        inputLeft(trayLeft-46.f),weather(width/2+228.f<=inputLeft){}
};
void drawBar(Canvas& c){
    float w=c.width/c.scale,h=c.height/c.scale;
    bool hasBat=status.battery>=0;
    BarLayout layout(w,hasBat);
    float statusLeft=layout.statusLeft,trayLeft=layout.trayLeft;
    // A zero-alpha layered pixel also drops mouse input.
    c.round({0,0,w,h},0,opt.dark?0x090b11:0x162033,max(.004f,(opt.dark?opt.darkAlpha:opt.lightAlpha)*.01f));
    if(barHot>=0){
        Box rects[]={{4,2,38,h-4},{w/2-115,2,216,h-4},{w/2+107,2,110,h-4},{trayLeft,2,34,h-4},
            {statusLeft,2,28,h-4},{w-30,2,28,h-4},{statusLeft+28,2,28,h-4},{statusLeft+56,2,68,h-4},
            {layout.inputLeft,2,46,h-4}};
        c.round(rects[barHot],7,accent(),.42f);
    }
    if(opt.logo)drawWindowsLogo(c,23.f,h/2.f);
    TrayIcons::draw(c,w,h);
    auto clock=nowText();
    c.text(clock,{w/2-120,1,240,h},14,0,500,1,L"Microsoft YaHei UI",.42f);
    c.text(clock,{w/2-120,0,240,h},14,0xffffff,500,1);
    wstring brief=cache.get(L"brief");
    if(layout.weather){
        drawWeatherIcon(c,brief,w/2+113,h);
        c.text(brief.empty()?L"天气":brief,{w/2+138,0,84,h},13,0xffffff,500);
    }
    c.text(InputMethod::current.label,{layout.inputLeft,0,46,h},14,0xffffff,500,1);
    c.glyph(0xe70e,{trayLeft,0,34,h},13,0xffffff);
    c.glyph(status.online?0xe701:0xe774,{statusLeft+3,0,24,h},15,0xffffff);
    c.glyph(status.muted||status.volume<=0?0xe74f:status.volume<45?0xe993:0xe995,{statusLeft+30,0,24,h},15,0xffffff);
    if(hasBat){
        wstring pct=to_wstring(status.battery)+L"%";
        c.text(pct,{statusLeft+56,1,35,h},12,0,500,2,L"Microsoft YaHei UI",.38f);
        c.text(pct,{statusLeft+56,0,35,h},12,0xffffff,500,2);
        drawBattery(c,statusLeft+94,h/2.f,status.battery,status.charging);
    }
    c.glyph(0xe713,{w-31,0,28,h},15,0xffffff);
}
void paintBar(){
    if(!bar||blocked||locked||!IsWindowVisible(bar))return;
    Canvas c(barRect.right-barRect.left,barRect.bottom-barRect.top,dpi);drawBar(c);c.present(bar,barRect.left,barRect.top);
}
int barHit(int x){
    float w=(barRect.right-barRect.left)/dpi,a=x/dpi;
    BarLayout layout(w,status.battery>=0);
    float statusLeft=layout.statusLeft;
    if(a<45&&opt.logo)return 0;
    if(a>=w-30)return 5;
    if(status.battery>=0&&a>=statusLeft+56)return 7;
    if(a>=statusLeft+28)return 6;
    if(a>=statusLeft)return 4;
    if(a>=layout.trayLeft)return 3;
    if(a>=layout.inputLeft)return InputMethod::hit;
    if(a>=w/2+107&&a<w/2+218&&layout.weather)return 2;
    if(std::abs(a-w/2)<106)return 1;
    return -1;
}
template<class F>void checkInputBar(F expect){
    InputMethod::check(expect);
    const auto oldRect=barRect;
    const auto oldScale=dpi;
    const int oldBattery=status.battery;
    bool fits=true;
    for(int battery:{-1,100})for(float scale:{1.f,1.25f,1.5f,2.f}){
        dpi=scale;status.battery=battery;barRect={0,0,px(1536),px(28)};
        BarLayout row(1536,battery>=0);
        fits=fits&&barHit(px(row.inputLeft+23))==InputMethod::hit&&
             barHit(px(row.trayLeft+16))==3&&barHit(px(row.statusLeft+16))==4;
    }
    dpi=oldScale;barRect=oldRect;status.battery=oldBattery;
    expect(fits,L"IME scaled hit regions with and without battery");
    expect(!BarLayout(800,true).weather&&BarLayout(1024,true).weather,L"IME and compact bar avoid weather overlap");
}
void layoutDock(){
    float width=deskW()/dpi;
    slot=clamp((width-42)/(apps.size()+3),40.f,56.f);
    visibleApps=min(int(apps.size()),max(1,int((width-42)/slot)-3));
    groupStart=clamp(groupStart,0,max(0,int(apps.size())-visibleApps));
    int total=px((max(1,visibleApps)+3)*slot+28),height=px(70);
    int left=screen.left+(deskW()-total)/2;
    int bottom=screen.bottom-px(8);
    if(!active){
        MONITORINFO info{sizeof(info)};
        GetMonitorInfoW(MonitorFromPoint({0,0},MONITOR_DEFAULTTOPRIMARY),&info);
        bottom=min(bottom,int(info.rcWork.bottom)-px(8));
    }
    dockRect={left,bottom-height,left+total,bottom};
}
Box tile(int i){
    return {9+i*slot+(visibleApps?0.f:slot)+(i>=visibleApps?10.f:0.f),2,slot,66};
}
int dockHit(int x,int y){
    for(int i=0;i<visibleApps+3;i++)if(tile(i).contains(x/dpi,y/dpi))return i;
    return -1;
}
int toolAt(int i){return opt.tools[i-visibleApps];}
float gapPosition(){
    if(!visibleApps&&!gesture.tool)return 9+slot/2;
    return gesture.tool?tile(visibleApps).x+gesture.gap*slot:9+(gesture.gap-groupStart)*slot;
}
void drawDock(Canvas& c){
    const float w=c.width/c.scale;
    c.round({0,0,w,70},21,opt.dark?0x20242e:0xf5f7ff,opt.dark?.88f:.82f);
    c.round({.6f,.6f,w-1.2f,68.8f},20,0xffffff,opt.dark?.29f:.62f,1);
    c.round({tile(visibleApps).x-6,13,1,44},.5f,contrast(),.23f);
    if(!visibleApps)c.text(L"+",{9,2,slot,66},24,sub(),400,1);
    HWND current=GetForegroundWindow();
    for(int i=0;i<visibleApps+3;i++){
        Box r=tile(i);
        bool hot=i==dockHot;
        if(i<int(offsets.size()))r.x+=offsets[i];
        bool source=gesture.dragging&&gesture.tool==(i>=visibleApps)&&
                    gesture.source==(gesture.tool?i-visibleApps:groupStart+i);
        if(hot||source){
            for(int ring=0;ring<5;ring++){
                float inset=float(ring);
                c.round({r.x+inset,4+inset,slot-inset*2,56-inset*2},13-inset,accent(),.055f);
            }
        }
        float size=min(44.f,slot-4);
        Box icon{r.x+(slot-size)/2,(66-size)/2-(hot?2:0),size,size};
        if(i<visibleApps){
            auto& item=apps[groupStart+i];
            bool focus=std::find(item.windows.begin(),item.windows.end(),current)!=item.windows.end();
            if(focus)c.round({r.x,5,slot,56},13,accent(),.21f);
            c.icon(themedIcon(item.path),item.path,icon);
            int dots=min(3,int(item.windows.size()));
            for(int j=0;j<dots;j++)c.round({r.x+slot/2+(j-(dots-1)*.5f)*7-2,59,4,4},2,focus?accent():sub(),.95f);
        }else{
            int tool=toolAt(i);
            const wchar_t* names[]={L"preferences-system",trashFull?L"user-trash-full":L"user-trash",L"view-app-grid"};
            int glyphs[]={0xe713,0xe74d,0xe80a};
            c.icon(names[tool],L"",icon,glyphs[tool]);
        }
        if(source){
            c.round({r.x+1,4,slot-2,60},12,bg(),gesture.remove?.95f:.45f);
            if(gesture.remove)c.text(L"移除",{r.x,6,slot,54},13,fg(),600,1);
        }
    }
    if(gesture.gap>=0)c.round({gapPosition()-1.5f,10,3,50},1.5f,accent());
    if(groupStart)c.glyph(0xe76b,{0,20,10,28},10,fg());
    if(groupStart+visibleApps<int(apps.size()))c.glyph(0xe76c,{w-11,20,10,28},10,fg());
}
ULONGLONG animStart=0;
bool hiding=false;
int dockY=0;
void paintDock(){
    if(!dock)return;
    // The layered window keeps its bitmap during the slide animation.
    Canvas frame(dockRect.right-dockRect.left,dockRect.bottom-dockRect.top,dpi);
    drawDock(frame);
    frame.present(dock,dockRect.left,dockY);
}
void placeDock(int y){
    dockY=y;
    SetWindowPos(dock,HWND_TOPMOST,dockRect.left,y,dockRect.right-dockRect.left,dockRect.bottom-dockRect.top,SWP_NOACTIVATE|SWP_SHOWWINDOW);
}
void showDock(){
    if(blocked||locked||revealed)return;
    KillTimer(host,hideTimer);
    if(IsWindowVisible(dock)){
        if(hiding){hiding=false;appearing=false;KillTimer(host,animateTimer);placeDock(dockRect.top);}
        return;
    }
    apps=groups();trashFull=recycleBinFull();layoutDock();
    hiding=false;appearing=true;dockHot=-1;configureEdge();
    dockY=dockRect.top+px(42);
    paintDock();placeDock(dockY);
    animStart=GetTickCount64();SetTimer(host,animateTimer,15,nullptr);
}
void hideDock(bool immediate){
    if(!immediate&&(gesture.busy()||hiding||!IsWindowVisible(dock)))return;
    if(immediate)cancelGesture();
    appearing=false;
    closeThumbs();
    if(!immediate){
        hiding=true;animStart=GetTickCount64();SetTimer(host,animateTimer,15,nullptr);return;
    }
    KillTimer(host,animateTimer);KillTimer(host,hideTimer);
    ShowWindow(dock,SW_HIDE);
    dockHot=-1;hiding=false;
}
void animateDock(){
    float t=min(1.f,(GetTickCount64()-animStart)/200.f);
    if(t>=1){
        KillTimer(host,animateTimer);
        if(hiding){hideDock(true);return;}
        appearing=false;placeDock(dockRect.top);
        POINT pt{};GetCursorPos(&pt);hoverDock(pt);return;
    }
    float a=hiding?t*t:(1-t)*(1-t);
    placeDock(dockRect.top+px((hiding?80.f:42.f)*a));
}
void checkLeave(){
    if(!inMenu&&!gesture.busy())SetTimer(host,hideTimer,200,nullptr);
}
struct Preview {
    HWND source=nullptr;
    HTHUMBNAIL thumb=nullptr;
    RECT box{};
};
vector<Preview> windows;
HTHUMBNAIL big=nullptr;
ULONGLONG previewTime=0;
int thumbW=0,thumbH=0;
bool registerPreview(HWND view,Preview& p,RECT r){
    if(!IsWindow(p.source)||FAILED(DwmRegisterThumbnail(view,p.source,&p.thumb)))return false;
    SIZE size{};
    if(SUCCEEDED(DwmQueryThumbnailSourceSize(p.thumb,&size))&&size.cx>0&&size.cy>0){
        double k=min(double(r.right-r.left)/size.cx,double(r.bottom-r.top)/size.cy);
        int padX=int((r.right-r.left-k*size.cx)/2),padY=int((r.bottom-r.top-k*size.cy)/2);
        InflateRect(&r,-padX,-padY);
    }
    DWM_THUMBNAIL_PROPERTIES prop{};
    prop.dwFlags=DWM_TNP_RECTDESTINATION|DWM_TNP_VISIBLE|DWM_TNP_OPACITY;
    prop.rcDestination=r;prop.fVisible=TRUE;prop.opacity=255;
    if(SUCCEEDED(DwmUpdateThumbnailProperties(p.thumb,&prop)))return true;
    DwmUnregisterThumbnail(p.thumb);p.thumb=nullptr;return false;
}
void endPeek(){
    KillTimer(host,peekTimer);
    if(big){DwmUnregisterThumbnail(big);big=nullptr;}
    ShowWindow(dim,SW_HIDE);ShowWindow(peek,SW_HIDE);
}
void closeThumbs(){
    KillTimer(host,previewTimer);KillTimer(host,previewAnimTimer);
    endPeek();
    for(auto& p:windows)if(p.thumb)DwmUnregisterThumbnail(p.thumb);
    windows.clear();thumbHot=-1;thumbGroup=-1;ShowWindow(popup,SW_HIDE);
}
void paintPreview(HDC dc){
    RECT r{};GetClientRect(popup,&r);
    if(!r.right||!r.bottom)return;
    Canvas c(r.right,r.bottom,dpi);
    c.round({0,0,r.right/dpi,r.bottom/dpi},0,bg());
    for(int i=0;i<int(windows.size());i++){
        auto& p=windows[i];float x=p.box.left/dpi,y=p.box.top/dpi,w=thumbW/dpi,h=thumbH/dpi;
        c.round({x+3,y+3,w-6,h-6},10,thumbHot==i?accent():contrast(),thumbHot==i?.18f:.045f);
        if(thumbHot==i)c.round({x+3,y+3,w-6,h-6},10,accent(),.95f,1.5f);
        if(!p.thumb)c.icon(L"",processPath(p.source),{x+w/2-18,y+h/2-30,36,36});
        c.text(caption(p.source),{x+10,y+h-29,w-20,24},12,fg());
    }
    if(c.end())BitBlt(dc,0,0,r.right,r.bottom,c.dc,0,0,SRCCOPY);
}
void showThumbs(){
    KillTimer(host,previewTimer);
    if(gesture.busy()||!opt.previews||dockHot<0||dockHot>=visibleApps||!IsWindowVisible(dock)||blocked)return;
    auto& item=apps[groupStart+dockHot];
    if(item.windows.empty())return;
    closeThumbs();
    thumbGroup=groupStart+dockHot;
    thumbW=min(px(238),deskW()-px(36));thumbH=px(172);
    int count=int(item.windows.size());
    int cols=min(count,max(1,(deskW()-px(24))/thumbW));
    int rows=(count+cols-1)/cols;
    if(rows*thumbH>deskH()-px(145))thumbH=max(px(50),(deskH()-px(145))/rows);
    int w=cols*thumbW+px(10),h=rows*thumbH+px(10);
    int x=clamp(int(dockRect.left)+px(tile(dockHot).x+slot/2)-w/2,int(screen.left)+4,int(screen.right)-w-4);
    int y=dockRect.top-h-px(6);
    SetWindowPos(popup,HWND_TOPMOST,x,y,w,h,SWP_NOACTIVATE);
    for(int i=0;i<count;i++){
        int tx=i%cols*thumbW+px(5),ty=i/cols*thumbH+px(5);
        Preview p{item.windows[i],nullptr,{tx,ty,tx+thumbW,ty+thumbH}};
        registerPreview(popup,p,{tx+px(9),ty+px(9),tx+thumbW-px(9),ty+thumbH-px(32)});
        windows.push_back(p);
    }
    InvalidateRect(popup,nullptr,FALSE);ShowWindow(popup,SW_SHOWNOACTIVATE);
    previewTime=GetTickCount64();
    if(opt.animation)SetTimer(host,previewAnimTimer,16,nullptr);
}
void animatePreview(){
    double a=min(1.,double(GetTickCount64()-previewTime)/max(1,opt.animation));
    DWM_THUMBNAIL_PROPERTIES p{};p.dwFlags=DWM_TNP_OPACITY;p.opacity=BYTE(255*a);
    for(auto &v:windows)if(v.thumb)DwmUpdateThumbnailProperties(v.thumb,&p);
    if(a>=1)KillTimer(host,previewAnimTimer);
}
void startPeek(){
    KillTimer(host,peekTimer);
    if(gesture.busy()||!opt.previews||!opt.peek||thumbHot<0||thumbHot>=int(windows.size())||blocked)return;
    auto& window=windows[thumbHot];
    if(!window.thumb||!IsWindow(window.source))return;
    RECT r=bounds(window.source);
    if(IsIconic(window.source)||!IntersectRect(&r,&r,&screen)){
        WINDOWPLACEMENT wp{sizeof(wp)};
        if(!GetWindowPlacement(window.source,&wp))return;
        r=wp.rcNormalPosition;
        if(!IntersectRect(&r,&r,&screen))r={screen.left+60,screen.top+60,screen.right-60,screen.bottom-100};
    }
    Preview p{window.source};
    moveTo(peek,r,false);
    if(!registerPreview(peek,p,{0,0,r.right-r.left,r.bottom-r.top}))return;
    big=p.thumb;
    Canvas layer(deskW(),deskH(),1);
    layer.round({0,0,float(deskW()),float(deskH())},0,bg());
    layer.photo(active||testing?opt.walls[opt.dark]:getWallpaper(),{0,0,float(deskW()),float(deskH())});
    layer.present(dim,screen.left,screen.top,BYTE(255*(100-opt.peekOpacity)/100));
    moveTo(dim,screen);moveTo(peek,r);
    for(HWND w:{dock,popup})SetWindowPos(w,HWND_TOPMOST,0,0,0,0,SWP_NOSIZE|SWP_NOMOVE|SWP_NOACTIVATE);
}
