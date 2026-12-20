#pragma once
#include "organizer.hpp"
#include "drawer_search.hpp"
#include <commctrl.h>

// The dock and previews are intentionally non-activating. The drawer has its
// own focusable popup with a native EDIT child for selection, paste and IME.
inline HWND drawerWindow=nullptr;
inline void closeDrawer();
inline void refreshDrawer();

namespace drawer_ui {
constexpr UINT dismiss=WM_APP+80;
constexpr int all=-1;
enum Part {None,Find,Clear,Close,Edit,Tab,Tabs,Cell,Add,MoveTo,Manage,Scroll};
struct Target {
    Part part=None;
    int id=0;
    bool operator==(Target b)const{return part==b.part&&id==b.id;}
};
struct Hit {Box box;Target target;};

struct State {
    HWND input=nullptr,previous=nullptr;
    HFONT font=nullptr;
    HBRUSH field=nullptr;
    bool editing=false,composing=false,modal=false,keyboard=false,dark=false;
    int zone=all,cursor=0,scroll=0,cols=4,rows=3,wheel=0;
    float scale=1,width=620,height=456,gridY=116;
    static constexpr float rowHeight=94.f;
    unsigned revision=0;
    wstring query;
    std::set<wstring> selected;
    vector<drawer_search::Key> index;
    vector<int> results;
    vector<Hit> hits;
    Target hover{},pressed{};
    float grab=0;
    int pixels(float v)const{return int(std::round(v*scale));}
    int top()const{return (screen.top+screen.bottom-pixels(height))/2-px(24);}
    unsigned fieldColor()const{return opt.dark?0x323947:0xffffff;}
    float searchWidth()const{return width-(organizer.enabled?222:157);}
    int totalRows()const{return (int(results.size())+cols-1)/cols;}
    int maxScroll()const{return max(0,totalRows()-rows);}
    int first()const{return scroll*cols;}
    Box thumb()const{
        float h=rows*rowHeight;
        float size=max(28.f,h*rows/max(rows,totalRows()));
        return {width-12,gridY+scroll*(h-size)/max(1,maxScroll()),4,size};
    }
    Target hit(int x,int y)const{
        for(const auto& h:hits)if(h.box.contains(x/scale,y/scale))return h.target;
        return {};
    }
    void scrollTo(int row){
        scroll=clamp(row,0,maxScroll());
        cursor=clamp(cursor,first(),first()+rows*cols-1);
        hover={};
    }
    void select(int i){
        cursor=clamp(i,0,max(0,int(results.size())-1));
        scroll=clamp(scroll,max(0,cursor/cols-rows+1),cursor/cols);
        keyboard=true;hover={};
    }
    void filter(){
        // Shell notifications are posted independently of EDIT notifications.
        // Rebuild before dereferencing an index from a previous enumeration.
        if(revision!=organizer.revision){rebuild();return;}
        std::array<vector<int>,6> buckets;
        for(int i=0;i<int(index.size());i++){
            if(zone!=all&&organizer.items[i].zone!=zone)continue;
            int rank=index[i].rank(query);
            if(rank>=0)buckets[rank].push_back(i);
        }
        results.clear();
        for(auto& bucket:buckets)results.insert(results.end(),bucket.begin(),bucket.end());
        cursor=scroll=wheel=0;keyboard=false;hover=pressed={};hits.clear();
    }
    void rebuild(){
        if(!organizer.enabled){editing=false;selected.clear();}
        if(!organizer.enabled||!organizer.findZone(zone))zone=all;
        // Keep checkmarks across searches and model refreshes, including a
        // file disappearing while a batch is being assembled.
        std::set<wstring> surviving;
        index.clear();index.reserve(organizer.items.size());
        for(const auto& item:organizer.items){
            index.emplace_back(item.name);
            if(selected.count(item.id))surviving.insert(item.id);
        }
        selected.swap(surviving);
        revision=organizer.revision;
        int old=scroll;filter();scrollTo(old);
    }
    void check(int i){
        if(revision!=organizer.revision||i<0||i>=int(results.size()))return;
        const auto& id=organizer.items[results[i]].id;
        if(!selected.erase(id))selected.insert(id);
    }
    void layout(int sw,int sh,float factor){
        // Leave room for the top bar and a revealed dock even at 200% scale.
        float available=sh-120.f*factor-12;
        scale=max(.1f,min({factor,(sw-24.f)/490.f,available/361.f}));
        width=std::floor(min(organizer.items.size()<=12?620.f:812.f,sw/scale-24));
        cols=clamp(int((width-40)/120),3,6);
        gridY=organizer.enabled?119.f:80.f;
        float maxHeight=available/scale;
        int capacity=clamp(int((maxHeight-gridY-54)/rowHeight),2,5);
        rows=clamp((int(organizer.items.size())+cols-1)/cols,min(3,capacity),capacity);
        height=gridY+rowHeight*rows+54;
        scrollTo(scroll);
    }
    void paint(Canvas& c,bool snapshot=false);
};
inline State ui;
inline COLORREF rgb(unsigned color){return RGB(color>>16,(color>>8)&255,color&255);}
inline unsigned onAccent(){
    unsigned a=accent();
    return .299*(a>>16)+.587*((a>>8)&255)+.114*(a&255)>152?0x172134:0xffffff;
}

inline void State::paint(Canvas& c,bool snapshot){
    hits.clear();
    const unsigned panel=opt.dark?0x202634:0xeff3fa;
    c.round({0,0,width,height},25,panel);
    c.round({.7f,.7f,width-1.4f,height-1.4f},24,contrast(),.14f,1);
    auto action=[&](Box box,Target target,wstring text,bool filled=false,bool enabled=true){
        if(enabled)hits.push_back({box,target});
        bool over=enabled&&hover==target;
        if(filled||over||target.part!=Tab)
            c.round(box,box.h/2,filled?accent():contrast(),filled?1.f:over?.105f:.052f);
        c.text(text,{box.x+6,box.y,box.w-12,box.h},13,filled?onAccent():fg(),
               filled?600:500,1,L"Microsoft YaHei UI",enabled?1.f:.42f);
    };
    auto glyphButton=[&](Box box,Part part,int glyph,float size){
        hits.push_back({box,{part}});
        c.round(box,box.h/2,contrast(),hover.part==part?.13f:.066f);
        c.glyph(glyph,box,size,fg());
    };
    c.text(L"桌面",{24,18,55,42},21,fg(),650);
    Box search{85,19,searchWidth(),41};
    c.round(search,13,fieldColor());
    if(snapshot||GetFocus()==input)c.round(search,13,accent(),.72f,1.4f);
    c.glyph(0xe721,{90,19,31,41},15,sub());
    if(snapshot)c.text(query.empty()?L"搜索应用、文件和文件夹":query,
        {124,19,search.w-77,41},14,query.empty()?sub():fg());
    if(input&&GetWindowTextLengthW(input))glyphButton({search.x+search.w-30,28,23,23},Clear,0xe711,10);
    hits.push_back({search,{Find}});
    if(organizer.enabled)action({width-125,23,59,33},{Edit},editing?L"完成":L"编辑",editing);
    glyphButton({width-56,23,33,33},Close,0xe711,13);
    if(organizer.enabled){
        float x=24;
        auto tabWidth=[](const wstring& name){
            float span=24;
            for(wchar_t ch:name)span+=ch<128?8.f:14.f;
            return clamp(span,56.f,146.f);
        };
        auto tab=[&](int id,const wstring& name){
            float span=tabWidth(name);
            action({x,75,span,31},{Tab,id},name,id==zone);
            x+=span+6;
        };
        tab(all,L"全部");
        // Preserve tab order on every click. Only displace tabs to make room
        // for the selection when it would otherwise be hidden in overflow.
        const auto current=organizer.findZone(zone);
        float reserve=current?tabWidth(current->name)+6:0;
        bool extra=false;
        auto fit=[&](const DeskZone& z){
            if(z.id==zone)reserve=0;
            if(x+tabWidth(z.name)+reserve<=width-66)tab(z.id,z.name);
            else extra=true;
        };
        for(const auto& z:organizer.zones)if(z.id)fit(z);
        if(auto inbox=organizer.findZone(0))fit(*inbox);
        if(extra)glyphButton({width-55,75,31,31},Tabs,0xe712,15);
    }
    const float pitch=(width-40)/cols;
    int count=int(results.size());
    if(!count){
        float mid=gridY+rows*rowHeight*.5f;
        c.glyph(query.empty()?0xe8b7:0xe721,{0,mid-42,width,42},32,sub());
        c.text(!query.empty()?L"没有找到匹配的桌面项目":zone<0?L"桌面暂无项目":L"这个分区暂时为空",
               {10,mid+7,width-20,30},15,sub(),500,1);
    }
    for(int i=first();i<min(count,first()+rows*cols);i++){
        const auto& item=organizer.items[results[i]];
        int row=i/cols;
        float x=20+(i%cols)*pitch,y=gridY+(row-scroll)*rowHeight;
        Box tile{x+3,y+2,pitch-6,rowHeight-5};
        Target target{Cell,i};hits.push_back({tile,target});
        bool chosen=selected.count(item.id)!=0,focus=cursor==i&&(keyboard||!query.empty());
        if(chosen||focus||hover==target)c.round(tile,14,chosen||focus?accent():contrast(),chosen?.18f:.075f);
        if(focus)c.round(tile,14,accent(),.82f,1.35f);
        organizer.icon(c,item,{x+pitch/2-23,y+10,46,46});
        c.text(item.name,{x+7,y+60,pitch-14,23},13,fg(),400,1);
        if(editing){
            Box dot{x+pitch-28,y+7,18,18};
            c.round(dot,9,chosen?accent():card());
            if(chosen)c.glyph(0xe73e,dot,11,onAccent());
            else c.round(dot,9,sub(),.6f,1);
        }
    }
    if(maxScroll()){
        c.round(thumb(),2,contrast(),.27f);
        hits.push_back({{width-19,gridY,17,rows*rowHeight},{Scroll}});
    }
    float y=height-47;
    c.round({25,y-6,width-50,1},0,contrast(),.085f);
    if(editing){
        c.text(L"已选 "+to_wstring(selected.size())+L" 项",{26,y,width-357,33},13,sub());
        if(zone>0)action({width-325,y,92,33},{Manage},L"管理分区");
        action({width-224,y,94,33},{Add},L"新建分区");
        action({width-121,y,96,33},{MoveTo},L"移至分区",!selected.empty(),!selected.empty());
    }else{
        c.text(to_wstring(count)+L" 个项目",{26,y,95,33},12,sub());
        int i=hover.part==Cell?hover.id:cursor;
        if(i>=0&&i<count&&(hover.part==Cell||keyboard||!query.empty()))
            c.text(organizer.items[results[i]].name,{122,y,width-148,33},12,sub(),400,2);
    }
}

inline void redraw(){
    if(drawerWindow)InvalidateRect(drawerWindow,nullptr,FALSE);
}
inline void restoreFocus(){
    auto previous=ui.previous;
    closeDrawer();
    if(IsWindowVisible(previous)&&!IsIconic(previous))SetForegroundWindow(previous);
}
inline void modal(bool value){
    ui.modal=value;ui.hover={};ui.pressed={};
    if(!value&&drawerWindow){
        SetFocus(ui.input);
        if(GetForegroundWindow()!=drawerWindow)PostMessageW(drawerWindow,dismiss,0,0);
    }
}
inline void problem(const wchar_t* message){
    modal(true);
    MessageBoxW(drawerWindow,message,L"Aurora · 桌面",MB_OK|MB_ICONWARNING);
    modal(false);
}
inline void tab(int id){
    if(id!=all&&!organizer.findZone(id))return;
    ui.zone=id;ui.filter();redraw();
}
inline int menu(HMENU m){
    POINT p{};GetCursorPos(&p);modal(true);
    int result=TrackPopupMenuEx(m,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,p.x,p.y,drawerWindow,nullptr);
    DestroyMenu(m);modal(false);
    return drawerWindow?result:0;
}
inline int chooseZone(bool moveItems){
    HMENU m=CreatePopupMenu();
    vector<int> zones;
    auto add=[&](int id,const wstring& text){
        wstring title;
        for(auto ch:text){title+=ch;if(ch==L'&')title+=ch;}
        zones.push_back(id);
        AppendMenuW(m,!moveItems&&ui.zone==id?MF_CHECKED:MF_STRING,zones.size(),title.c_str());
    };
    if(!moveItems)add(all,L"全部");
    for(const auto& z:organizer.zones)if(z.id)add(z.id,z.name);
    add(0,L"待整理");
    int command=menu(m);
    return command>0&&command<=int(zones.size())?zones[command-1]:-2;
}
inline void manage(int zone){
    auto current=organizer.findZone(zone);
    if(!current||zone<=0)return;
    wstring name=current->name;
    auto m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING,1,L"重命名分区");
    AppendMenuW(m,MF_STRING,2,L"解散分区");
    int command=menu(m);
    if(!command)return;
    modal(true);
    bool ok=true;
    if(command==1){
        if(zoneName(drawerWindow,name)&&drawerWindow)ok=organizer.rename(zone,name);
    }else{
        auto warning=L"解散「"+name+L"」？其中的项目会回到「待整理」，原文件会保留。";
        if(MessageBoxW(drawerWindow,warning.c_str(),L"Aurora",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES&&drawerWindow)
            ok=organizer.dissolve(zone);
    }
    modal(false);
    if(!ok)problem(L"未能保存分区更改。");
    refreshDrawer();
}
inline void moveSelection(bool create){
    int dest;
    if(create){
        wstring name;
        modal(true);
        bool accepted=zoneName(drawerWindow,name);
        modal(false);
        if(!accepted||!drawerWindow)return;
        dest=organizer.create(name);
        if(dest<0){problem(L"未能创建该分区，请检查名称或可用空间。");return;}
    }else{
        dest=chooseZone(true);
        if(dest<0)return;
    }
    if(!ui.selected.empty()){
        vector<wstring> ids(ui.selected.begin(),ui.selected.end());
        if(!organizer.assign(ids,dest)){problem(L"未能移动所选项目，请检查文件是否仍在桌面。");return;}
        ui.selected.clear();
    }
    refreshDrawer();
    SetWindowTextW(ui.input,L"");tab(dest);
}
inline void click(Target t){
    if(!drawerWindow)return;
    if(organizer.revision!=ui.revision){refreshDrawer();return;}
    if(IsWindowVisible(drawerWindow))SetFocus(ui.input);
    switch(t.part){
        case Cell:
            if(t.id<0||t.id>=int(ui.results.size()))break;
            if(ui.editing){ui.check(t.id);ui.cursor=t.id;break;}
            {
                auto id=organizer.items[ui.results[t.id]].id;
                if(organizer.launch(id))closeDrawer();
                else if(drawerWindow)problem(L"无法打开此项目，请检查文件或快捷方式。");
            }
            return;
        case Clear:SetWindowTextW(ui.input,L"");break;
        case Close:restoreFocus();return;
        case Edit:ui.editing=!ui.editing;ui.selected.clear();break;
        case Tab:tab(t.id);break;
        case Tabs:tab(chooseZone(false));break;
        case Add:moveSelection(true);break;
        case MoveTo:moveSelection(false);break;
        case Manage:manage(ui.zone);break;
        default:break;
    }
    redraw();
}
inline bool key(WPARAM code){
    if(ui.composing||ui.modal)return false;
    if(ui.revision!=organizer.revision){
        ui.rebuild();redraw();
        // A disappearing item must not turn an Enter intended for it into a
        // launch of whichever file now happens to occupy its old cell.
        if(code==VK_RETURN)return true;
    }
    bool ctrl=(GetKeyState(VK_CONTROL)&0x8000)!=0;
    switch(code){
        case VK_ESCAPE:
            if(ui.editing)click({Edit});else restoreFocus();
            return true;
        case VK_RETURN:
            if(ctrl&&ui.editing&&!ui.selected.empty())click({MoveTo});
            else click({Cell,ui.cursor});
            return true;
        case VK_TAB:{
            if(!organizer.enabled)return true;
            vector<int> tabs{all};
            for(auto& z:organizer.zones)if(z.id)tabs.push_back(z.id);
            tabs.push_back(0);
            int n=int(tabs.size()),i=int(std::find(tabs.begin(),tabs.end(),ui.zone)-tabs.begin());
            tab(tabs[(i+(GetKeyState(VK_SHIFT)<0?n-1:1))%n]);return true;
        }
        case 'A':
            if(!ui.editing||!ctrl||!ui.query.empty())return false;
            for(int i:ui.results)ui.selected.insert(organizer.items[i].id);
            break;
        case VK_DOWN:ui.select(ui.cursor+ui.cols);break;
        case VK_UP:ui.select(ui.cursor-ui.cols);break;
        case VK_LEFT:case VK_RIGHT:
            if(!ui.keyboard&&!ui.query.empty())return false;
            ui.select(ui.cursor+(code==VK_LEFT?-1:1));break;
        case VK_PRIOR:case VK_NEXT:ui.select(ui.cursor+(code==VK_PRIOR?-1:1)*ui.cols*ui.rows);break;
        default:return false;
    }
    redraw();return true;
}
inline LRESULT CALLBACK inputProc(HWND w,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    switch(msg){
        case WM_IME_STARTCOMPOSITION:ui.composing=true;break;
        case WM_IME_ENDCOMPOSITION:ui.composing=false;break;
        case WM_KEYDOWN:
            if(!ui.composing&&(lp&(1u<<30))&&(wp==VK_RETURN||wp==VK_ESCAPE))return 0;
            if(key(wp))return 0;
            break;
        case WM_CHAR:if(wp==VK_RETURN||wp==VK_ESCAPE||wp==VK_TAB)return 0;break;
        case WM_MOUSEWHEEL:return SendMessageW(GetParent(w),msg,wp,lp);
        case WM_LBUTTONDOWN:ui.keyboard=false;break;
        case WM_PAINT:{
            auto result=DefSubclassProc(w,msg,wp,lp);
            if(!GetWindowTextLengthW(w)&&!ui.composing){
                HDC dc=GetDC(w);RECT box{};GetClientRect(w,&box);box.left+=3;
                auto old=SelectObject(dc,ui.font);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,rgb(sub()));
                DrawTextW(dc,L"搜索应用、文件和文件夹",-1,&box,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS);
                SelectObject(dc,old);ReleaseDC(w,dc);
            }
            return result;
        }
        case WM_NCDESTROY:RemoveWindowSubclass(w,inputProc,1);break;
    }
    return DefSubclassProc(w,msg,wp,lp);
}
inline void drag(float y){
    auto track=ui.rows*State::rowHeight-ui.thumb().h;
    if(track>0)ui.scrollTo(int(std::round((y-ui.grab-ui.gridY)*ui.maxScroll()/track)));
    redraw();
}
inline LRESULT CALLBACK windowProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    const int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
    switch(msg){
        case WM_CLOSE:restoreFocus();return 0;
        case WM_ACTIVATE:
            if(LOWORD(wp)==WA_INACTIVE&&!ui.modal)PostMessageW(w,dismiss,0,0);
            break;
        case dismiss:
            if(!ui.modal&&GetForegroundWindow()!=w)closeDrawer();
            return 0;
        case WM_SETFOCUS:if(ui.input)SetFocus(ui.input);return 0;
        case WM_ERASEBKGND:return 1;
        case WM_CTLCOLOREDIT:{
            HDC dc=(HDC)wp;
            SetTextColor(dc,rgb(fg()));SetBkColor(dc,rgb(ui.fieldColor()));
            return (LRESULT)ui.field;
        }
        case WM_COMMAND:
            if((HWND)lp==ui.input&&HIWORD(wp)==EN_CHANGE){
                wchar_t value[256]{};GetWindowTextW(ui.input,value,256);
                ui.query=drawer_search::normalize(value);ui.filter();
            }
            redraw();return 0;
        case WM_PAINT:{
            PAINTSTRUCT ps{};
            HDC dc=BeginPaint(w,&ps);
            Canvas c(ui.pixels(ui.width),ui.pixels(ui.height),ui.scale);
            if(ui.revision!=organizer.revision)ui.rebuild();
            if(c.valid){
                ui.paint(c);
                if(c.end())BitBlt(dc,0,0,c.width,c.height,c.dc,0,0,SRCCOPY);
            }
            EndPaint(w,&ps);return 0;
        }
        case WM_MOUSEWHEEL:{
            ui.wheel+=GET_WHEEL_DELTA_WPARAM(wp);
            int lines=ui.wheel/WHEEL_DELTA;ui.wheel%=WHEEL_DELTA;
            if(lines){ui.scrollTo(ui.scroll-lines);redraw();}
            return 0;
        }
        case WM_MOUSEMOVE:{
            if(ui.pressed.part==Scroll){drag(y/ui.scale);return 0;}
            auto target=ui.hit(x,y);
            if(!(target==ui.hover)){ui.hover=target;redraw();}
            SetCursor(LoadCursorW(nullptr,target.part==None||target.part==Scroll?IDC_ARROW:IDC_HAND));
            track(w);return 0;
        }
        case WM_MOUSELEAVE:ui.hover={};redraw();return 0;
        case WM_RBUTTONUP:{
            auto target=ui.hit(x,y);
            if(target.part==Tab&&target.id>0)manage(target.id);
            return 0;
        }
        case WM_LBUTTONDOWN:{
            ui.pressed=ui.hit(x,y);
            if(ui.pressed.part==Scroll){
                auto t=ui.thumb();float py=y/ui.scale;
                ui.grab=py>=t.y&&py<t.y+t.h?py-t.y:t.h/2;
                SetCapture(w);drag(py);
            }
            return 0;
        }
        case WM_LBUTTONUP:{
            auto down=ui.pressed;ui.pressed={};
            if(GetCapture()==w)ReleaseCapture();
            if(down==ui.hit(x,y))click(down);
            return 0;
        }
        case WM_CAPTURECHANGED:ui.pressed={};return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}

inline void position(){
    auto& d=ui;
    d.dark=opt.dark;
    int w=d.pixels(d.width),h=d.pixels(d.height);
    int x=(screen.left+screen.right-w)/2,y=d.top();
    SetWindowPos(drawerWindow,nullptr,x,y,w,h,SWP_NOACTIVATE|SWP_NOZORDER);
    int r=d.pixels(50);
    auto region=CreateRoundRectRgn(0,0,w+1,h+1,r,r);
    if(region&&!SetWindowRgn(drawerWindow,region,TRUE))DeleteObject(region);
    auto font=CreateFontW(-d.pixels(15),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                          OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
    auto field=CreateSolidBrush(rgb(d.fieldColor()));
    std::swap(field,d.field);
    SendMessageW(d.input,WM_SETFONT,(WPARAM)font,FALSE);
    if(d.font)DeleteObject(d.font);
    if(field)DeleteObject(field);
    d.font=font;
    SendMessageW(d.input,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,0);
    MoveWindow(d.input,d.pixels(122),d.pixels(29),d.pixels(d.searchWidth()-72),d.pixels(23),TRUE);
}
inline bool create(){
    ui=State{};
    ui.previous=GetForegroundWindow();
    ui.layout(deskW(),deskH(),dpi);
    ui.rebuild();
    WNDCLASSEXW wc{};
    wc.cbSize=sizeof(wc);wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=windowProc;
    setAppIcons(wc);
    wc.lpszClassName=L"AuroraDesktop.Drawer.1";wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.style=CS_DROPSHADOW;
    if(!RegisterClassExW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
    drawerWindow=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_TOPMOST,wc.lpszClassName,
        L"Aurora · 桌面抽屉",WS_POPUP|WS_CLIPCHILDREN,0,0,1,1,nullptr,nullptr,wc.hInstance,nullptr);
    if(!drawerWindow)return false;
    SetLayeredWindowAttributes(drawerWindow,0,246,LWA_ALPHA);
    ui.input=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,
        0,0,1,1,drawerWindow,(HMENU)1,wc.hInstance,nullptr);
    if(!ui.input||!SetWindowSubclass(ui.input,inputProc,1,0)){closeDrawer();return false;}
    SendMessageW(ui.input,EM_SETLIMITTEXT,255,0);
    position();return true;
}
} // namespace drawer_ui

inline void closeDrawer(){
    if(!drawerWindow)return;
    auto w=drawerWindow;drawerWindow=nullptr;
    DestroyWindow(w);
    if(drawer_ui::ui.font)DeleteObject(drawer_ui::ui.font);
    if(drawer_ui::ui.field)DeleteObject(drawer_ui::ui.field);
    drawer_ui::ui=drawer_ui::State{};
    if(ZoneUI::panels.empty())DesktopItems::icons.releaseIdle();
}
inline void toggleDrawer(){
    if(drawerWindow){drawer_ui::restoreFocus();return;}
    if(!drawer_ui::create()){appendLog(L"桌面抽屉创建失败。");return;}
    ShowWindow(drawerWindow,SW_SHOW);SetForegroundWindow(drawerWindow);
    SetFocus(drawer_ui::ui.input);UpdateWindow(drawerWindow);
}
inline void refreshDrawer(){
    if(!drawerWindow)return;
    auto& d=drawer_ui::ui;
    if(d.revision!=organizer.revision)d.rebuild();
    auto oldWidth=d.width,oldHeight=d.height,oldScale=d.scale,oldY=d.gridY;
    d.layout(deskW(),deskH(),dpi);
    RECT r{};GetWindowRect(drawerWindow,&r);
    if(d.width!=oldWidth||d.height!=oldHeight||d.scale!=oldScale||d.gridY!=oldY||d.dark!=opt.dark||
       r.left!=(screen.left+screen.right-d.pixels(d.width))/2||
       r.top!=d.top()){
        drawer_ui::position();
        InvalidateRect(d.input,nullptr,TRUE);
    }
    drawer_ui::redraw();
}

#include "drawer_checks.hpp"
