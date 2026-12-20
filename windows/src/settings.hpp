#pragma once
#include "organizer.hpp"
constexpr int cw=688,ch=506;
enum Cmd {
    exitApp=100,applyDesktop,leaveDesktop,restoreAll,openFolder,setCity,refreshCity,openLock,pickWall,showTrayCmd,openStart,
    toggleLogo,togglePreviews,togglePeek,toggleCursor,toggleLock,closeSettings,minimizeSettings,zoomSettings,toggleMode,
    nextPage=140,selectMode=150,selectAccent=160,wallChoice=180,tune=200,pinFile=230,presetChoice=240,toggleStartup=250,
    toggleOrganizer,toggleDesktopIcons,openDrawer
};
struct Hit {Box box;int id;};
vector<Hit> hits;
int hot=-1;
bool maximized=false,centerActive=true;
float centerScale=1;
int hitCenter(int x,int y){
    for(auto& h:hits)if(h.box.contains(x/centerScale,y/centerScale))return h.id;
    return -1;
}
void drawCenter(Canvas& c){
    hits.clear();
    auto ink=fg(),secondary=sub(),base=bg(),sheet=card(),selected=accent();
    auto hit=[&](Box b,int id){hits.push_back({b,id});};
    auto button=[&](Box r,const wstring& label,int id,bool primary=false){
        hit(r,id);c.round(r,8,primary?selected:contrast(),primary?1.f:(hot==id?.14f:.065f));
        if(primary&&hot==id)c.round(r,8,0xffffff,.1f);
        c.text(label,r,13,primary?0xffffff:ink,600,1);
    };
    auto heading=[&](float y,const wstring& label){c.text(label,{42,y,590,25},15,ink,600);};
    auto row=[&](float y,const wstring& label,const wstring& help,int id,bool on){
        Box r{40,y,608,54};hit(r,id);
        c.round(r,10,sheet);
        if(hot==id)c.round(r,10,contrast(),.04f);
        c.text(label,{56,y+6,500,22},13,ink,600);
        c.text(help,{56,y+28,501,19},11.5f,secondary);
        c.round({589,y+16,42,23},12,on?selected:secondary,on?1.f:.5f);
        c.round({on?610.f:592.f,y+19,17,17},9,0xffffff);
    };
    auto step=[&](float y,const wstring& label,int value,const wchar_t* unit,int pair){
        c.round({40,y,608,41},8,sheet);
        c.text(label,{56,y,367,41},13,ink);
        button({481,y+5,36,31},L"−",tune+pair*2);
        c.text(to_wstring(value)+unit,{517,y,77,41},13,ink,600,1);
        button({594,y+5,36,31},L"+",tune+pair*2+1);
    };
    c.round({0,0,cw,ch},14,base);
    c.round({.5f,.5f,cw-1,ch-1},14,contrast(),.16f,1);
    c.text(L"Aurora  ·  外观设置",{145,7,398,27},14,ink,600,1);
    c.text(opt.dark?L"切换到浅色":L"切换到深色",{18,6,120,30},12,hot==toggleMode?selected:ink,500);
    hit({10,5,109,30},toggleMode);
    const unsigned dots[]={0xfdc92d,0x28d33f,0xfe6254};
    const int commands[]={minimizeSettings,zoomSettings,closeSettings};
    for(int i=0;i<3;i++){
        float x=cw-80+i*26;
        hit({x-5,8,24,24},commands[i]);
        c.round({x,13,14,14},7,centerActive||testing||hot==commands[i]?dots[i]:0x959aa3);
        if(hot>=closeSettings&&hot<=zoomSettings)c.glyph(i==0?0xe921:i==1?0xe922:0xe8bb,{x,13,14,14},8,0x492827);
    }
    const wchar_t* pages[]={L"外观",L"状态栏",L"Dock",L"壁纸",L"锁屏与登录",L"备份与恢复",L"桌面收纳"};
    const int icons[]={0xe790,0xe9d9,0xe7f4,0xeb9f,0xe72e,0xe777,0xe8a9};
    for(int i=0;i<7;i++){
        float x=20+93*i;
        Box box{x,43,90,52};hit(box,nextPage+i);
        if(page==i||hot==nextPage+i)c.round(box,9,contrast(),page==i?.095f:.045f);
        c.glyph(icons[i],{x,48,90,19},17,page==i?selected:ink);
        c.text(pages[i],{x,69,90,21},12,ink,page==i?600:400,1);
    }
    if(page==0){
        heading(108,L"外观模式");
        for(int i=0;i<2;i++){
            float x=40+i*310;
            bool chosen=i==opt.dark;
            Box r{x,138,298,125};hit(r,selectMode+i);
            c.round(r,12,chosen?selected:sheet);
            if(!c.photo(opt.walls[i],{x+6,144,286,86},8)){
                c.round({x+6,144,286,86},8,i?0x223357:0x91c4ed);
                c.glyph(i?0xe708:0xe706,{x,144,298,86},35,0xffffff);
            }
            c.text(i?L"深色":L"浅色",{x,230,298,33},14,chosen?0xffffff:ink,600,1);
        }
        heading(266,L"强调色");
        for(int i=0;i<8;i++){
            float x=42+i*48;
            c.round({x,298,33,33},17,accents[i]);hit({x-3,295,40,40},selectAccent+i);
            if(i==opt.accent)c.glyph(0xe73e,{x,298,33,33},16,0xffffff);
        }
        row(339,L"Bibata Modern Ice 指针",L"启用桌面后生效，退出时重新载入系统指针。",toggleCursor,opt.cursor);
        row(398,L"开机自启动",opt.enabled?L"登录 Windows 后自动启用 Aurora 桌面，不弹出设置。":
            L"启用桌面后生效，返回预览或一键还原后暂停。",toggleStartup,opt.autostart);
    }else if(page==1){
        heading(110,L"半透明顶栏");
        row(143,L"左侧开始菜单",L"后台应用排列在左侧。使用右侧箭头可访问原生托盘。",toggleLogo,opt.logo);
        step(204,L"浅色不透明度",opt.lightAlpha,L"%",0);
        step(251,L"深色不透明度",opt.darkAlpha,L"%",1);
        heading(302,L"天气   ·   Open-Meteo");
        c.round({40,336,608,105},10,sheet);
        auto city=cache.get(L"city");
        c.text(city.empty()?L"手动选择城市":city+L"    "+cache.get(L"brief"),{56,344,344,27},15,ink,600);
        c.text(city.empty()?L"无需设备定位，锁屏时暂停更新。":cache.get(L"range"),{56,373,372,20},12,secondary);
        c.text(weather.process?L"正在更新…":cache.get(L"time")+(cache.number(L"offline",0)?L"   离线缓存":L"   每 30 分钟更新"),{56,401,410,22},12,secondary);
        button({442,351,90,34},L"选择城市",setCity,true);button({542,351,90,34},L"刷新",refreshCity);
    }else if(page==2){
        row(101,L"窗口预览",L"悬停运行中的应用，显示各窗口的实时缩略图。",togglePreviews,opt.previews);
        int preset=opt.preset();
        c.text(L"悬停速度",{56,156,120,34},13,ink,600);
        for(int i=0;i<3;i++){
            const wchar_t* names[]={L"快速",L"标准",L"舒缓"};
            button({192+i*118.f,159,110,29},names[i],presetChoice+i,i==preset);
        }
        c.text(preset<0?L"自定义":L"",{548,156,84,34},12,secondary,500,1);
        step(192,L"预览延迟",opt.delay,L" ms",2);
        step(236,L"预览淡入时间",opt.animation,L" ms",3);
        row(280,L"窗口透视  ·  Peek",opt.previews?L"悬停缩略图预览完整窗口，保留当前应用的焦点。":
            L"开启窗口预览后可用，原有透视设置将保留。",togglePeek,opt.previews&&opt.peek);
        if(!opt.previews)hits.pop_back();
        step(337,L"透视延迟",opt.peekDelay,L" ms",4);
        step(381,L"其他窗口可见度",opt.peekOpacity,L"%",5);
        c.text(L"拖入应用即可固定，拖动排序，向上拖出可移除。",{44,425,468,25},12,secondary);
        button({532,425,116,27},L"添加应用",pinFile);
    }else if(page==3){
        heading(110,opt.dark?L"深色模式壁纸":L"浅色模式壁纸");
        button({531,105,114,32},L"选择本地图片",pickWall);
        for(int i=0;i<10;i++){
            const int gridRow=i/5;
            float x=40+i%5*123,y=156+gridRow*127;
            Box b{x,y,115,113};hit(b,wallChoice+i);
            bool chosen=opt.walls[opt.dark]==gallery(i);
            c.round(b,10,chosen?selected:sheet);
            if(!c.photo(gallery(i),{x+4,y+4,107,79},7))c.glyph(0xeb9f,{x,y,115,78},24,secondary);
            c.text(labels[i],{x,y+82,115,29},11,chosen?0xffffff:ink,500,1);
        }
        c.text(L"分开记忆浅色与深色壁纸。图片来源   Studio Ghibli",{42,408,608,28},12,secondary);
    }else if(page==4){
        heading(109,L"Windows 锁屏");
        row(142,L"背景跟随深浅模式",L"使用模糊壁纸，保留系统时钟、账户和 Windows Hello。",toggleLock,opt.lock);
        c.photo(opt.walls[opt.dark],{41,211,280,157},11);
        c.round({41,211,280,157},11,0x111625,.4f);
        c.glyph(0xe72e,{42,225,280,56},24,0xffffff);
        c.text(nowText(),{42,278,280,32},14,0xffffff,500,1);
        c.text(L"登录背景",{345,215,278,29},15,ink,600);
        c.text(L"在系统设置中开启登录界面沿用锁屏图片。",{345,247,298,26},12,secondary);
        c.text(L"无法备份的锁屏模式会保留原样。",{345,273,298,26},12,secondary);
        button({346,319,164,36},L"打开锁屏设置",openLock);
        c.text(L"如果系统使用 Windows 聚焦或幻灯片，自动同步可能不可用。",{43,389,600,35},12,secondary);
    }else if(page==6){
        heading(108,L"桌面图标");
        row(138,L"隐藏桌面图标和分区",active?L"双击桌面空白处也可以切换。退出时恢复 Windows 原有状态。":
            L"启用 Aurora 桌面后生效。双击桌面空白处即可切换。",toggleDesktopIcons,organizer.hidden);
        row(198,L"分区收纳",L"未归类的项目放入「待整理」。关闭后保留布局，原文件位置不变。",toggleOrganizer,organizer.enabled);
        c.text(L"拖动标题移动分区，拖动边角调整大小。框选图标后右键新建分区。",{53,257,592,28},12,secondary);
        heading(295,L"桌面抽屉");
        c.round({40,326,608,101},12,sheet);
        c.icon(L"view-app-grid",L"",{56,352,48,48},0xe8a9);
        c.text(L"点击 Dock 九宫格，随时查找桌面项目",{122,340,390,28},14,ink,600);
        c.text(L"支持名称、拼音全拼和首字母。试试输入 wx 查找微信。",{122,371,384,30},12,secondary);
        button({512,359,114,35},L"打开抽屉",openDrawer,true);
    }else{
        heading(110,L"桌面与系统设置");
        c.round({40,146,608,129},12,sheet);
        c.text(active?L"正在使用 Aurora 桌面":L"预览模式",{57,156,560,31},16,ink,600);
        c.text(opt.enabled&&opt.autostart?L"退出将恢复图标、任务栏、工作区与指针，下次登录仍会自动启用。":
               L"退出将恢复图标、任务栏、工作区与指针。已应用的壁纸将保留。",{57,192,575,24},13,secondary);
        c.text(L"一键还原会暂停自启动，撤销 Aurora 的个性化设置并保留后续修改。",{57,222,575,24},13,secondary);
        button({40,293,174,41},L"一键还原并退出",restoreAll,true);
        button({224,293,150,41},L"打开备份目录",openFolder);
        button({384,293,132,41},L"退出 Aurora",exitApp);
        c.text(L"快捷键   Ctrl + Alt + F11   打开设置      Ctrl + Alt + F12   退出",{42,358,603,25},12,secondary);
        c.text(L"紧急恢复   Aurora.exe --restore",{42,394,603,24},12,secondary);
    }
    c.round({18,456,cw-36,1},0,contrast(),.10f);
    c.round({26,478,8,8},4,active?0x27bb72:0xe5a83a);
    c.text(notice.empty()?(active?L"桌面已启用":L"预览中，尚未接管任务栏"):notice,{44,463,460,36},12,secondary);
    button({519,465,148,33},active?L"返回预览":L"启用 Aurora 桌面",active?leaveDesktop:applyDesktop,true);
}
void paintCenter(){
    if(!IsWindowVisible(center)||IsIconic(center))return;
    RECT r{};GetWindowRect(center,&r);
    Canvas c(int(cw*centerScale),int(ch*centerScale),centerScale);
    drawCenter(c);c.present(center,r.left,r.top);
}
void showCenter(int which){
    page=which;
    MONITORINFO info{sizeof(info)};
    GetMonitorInfoW(MonitorFromPoint({0,0},MONITOR_DEFAULTTOPRIMARY),&info);
    auto r=info.rcWork;
    float fit=min((r.right-r.left-16.f)/cw,(r.bottom-r.top-16.f)/ch);
    centerScale=min(maximized?fit:dpi,fit);
    int w=int(cw*centerScale),h=int(ch*centerScale);
    if(!IsWindowVisible(center)||maximized){
        SetWindowPos(center,HWND_TOP,(r.left+r.right-w)/2,(r.top+r.bottom-h)/2,w,h,SWP_NOACTIVATE);
    }
    ShowWindow(center,SW_RESTORE);SetForegroundWindow(center);paintCenter();
}
wstring chooseFile(bool program){
    wchar_t file[4096]{};
    OPENFILENAMEW of{sizeof(of)};
    of.hwndOwner=center;of.lpstrFile=file;of.nMaxFile=4096;
    of.lpstrFilter=program?L"Windows 程序和快捷方式\0*.exe;*.lnk\0\0":L"图片\0*.jpg;*.jpeg;*.png;*.bmp\0\0";
    of.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|(program?OFN_NODEREFERENCELINKS:0);
    return GetOpenFileNameW(&of)?file:L"";
}
INT_PTR CALLBACK cityDialog(HWND w,UINT msg,WPARAM wp,LPARAM){
    if(msg==WM_INITDIALOG){
        SendDlgItemMessageW(w,101,EM_SETLIMITTEXT,70,0);return TRUE;
    }
    if(msg==WM_COMMAND){
        if(LOWORD(wp)==IDOK){
            wchar_t city[80]{};GetDlgItemTextW(w,101,city,80);
            if(wcslen(city)<2||wcschr(city,'"')||wcschr(city,'\\'))return TRUE;
            if(!weather.start(L"weather",city))notice=L"天气服务不可用";
            EndDialog(w,IDOK);return TRUE;
        }
        if(LOWORD(wp)==IDCANCEL){EndDialog(w,IDCANCEL);return TRUE;}
    }
    return FALSE;
}
