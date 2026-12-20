#pragma once
#include "organizer.hpp"
#include "dock_input.hpp"

// One nonactivating window per visible group. Empty space between windows
// belongs to Explorer, including desktop selection and its context menu.
namespace ZoneUI {
constexpr wchar_t windowClass[]=L"AuroraDesktop.Zone.1";
constexpr int minW=206,minH=134,gutter=12,header=42,rowHeight=78,dragTimerId=1;
enum Part {Body,Title,Tile,NewGroup,More,Page,Scroll,Resize};
enum Edge {Left=1,Top=2,Right=4,Bottom=8};
struct Hit { Part part=Body;int index=-1; };
inline int width(RECT r){return r.right-r.left;}
inline int height(RECT r){return r.bottom-r.top;}
inline RECT area(){
    int top=max(28,int(std::ceil((barRect.bottom-screen.top)/dpi)));
    return {14,top+12,int(deskW()/dpi)-14,int(deskH()/dpi)-90};
}
inline POINT pixels(RECT r){return {screen.left+px(float(r.left)),screen.top+px(float(r.top))};}
inline POINT local(RECT r,POINT p){
    auto q=pixels(r);
    return {LONG(std::floor((p.x-q.x)/dpi)),LONG(std::floor((p.y-q.y)/dpi))};
}
inline bool overlaps(RECT a,RECT b){
    return a.left<b.right+4&&b.left<a.right+4&&a.top<b.bottom+4&&b.top<a.bottom+4;
}
struct Cell { int id; RECT bounds; };
using Sheet=vector<Cell>;
inline bool fits(const Sheet& page,RECT r,int except=-1){
    for(auto& slot:page)if(slot.id!=except&&overlaps(r,slot.bounds))return false;
    return true;
}
// Candidate positions are at the start of a row or beside an existing group.
// The search is independent of screen resolution and the number of files.
inline bool findRoom(const Sheet& page,RECT work,int w,int h,RECT& result){
    std::set<LONG> rows{work.top};
    for(auto& slot:page)rows.insert(slot.bounds.bottom+gutter);
    for(LONG y:rows){
        if(y+h>work.bottom)break;
        LONG x=work.left;
        while(x+w<=work.right){
            RECT r{x,y,x+w,y+h};
            for(auto& slot:page)if(overlaps(r,slot.bounds))x=max(x,slot.bounds.right+gutter);
            if(x==r.left){result=r;return true;}
        }
    }
    return false;
}
inline vector<Sheet> plan(const vector<DeskZone>& groups,RECT work){
    vector<Sheet> pages(1);
    // Only reflow groups that no longer fit. Temporary smaller screens never
    // overwrite saved positions. Extra pages keep crowded layouts usable.
    for(auto& z:groups){
        auto r=z.bounds;
        bool placed=!IsRectEmpty(&r);
        int w=clamp(placed?width(r):(z.id?258:336),minW,width(work));
        int h=clamp(placed?height(r):(z.id?212:368),minH,height(work));
        auto& page=pages.back();
        if(placed){
            r.left=clamp(r.left,work.left,work.right-w);
            r.top=clamp(r.top,work.top,work.bottom-h);
            r.right=r.left+w;r.bottom=r.top+h;
        }
        if((!placed||!fits(page,r))&&!findRoom(page,work,w,h,r)&&
           !findRoom(page,work,minW,minH,r)){
            pages.emplace_back();
            r={work.left,work.top,work.left+w,work.top+h};
        }
        pages.back().push_back({z.id,r});
    }
    return pages;
}
inline int snap(int value,std::initializer_list<int> stops){
    for(int at:stops)if(std::abs(value-at)<=7)return at;
    return value;
}
inline RECT adjusted(RECT r,RECT work,const Sheet& page,int id,int dx,int dy,int grip){
    long w=width(r),h=height(r);
    if(!grip)OffsetRect(&r,dx,dy);
    if(grip&Left)r.left+=dx;
    if(grip&Top)r.top+=dy;
    if(grip&Right)r.right+=dx;
    if(grip&Bottom)r.bottom+=dy;
    for(auto& slot:page)if(slot.id!=id){
        auto b=slot.bounds;
        if(!grip||(grip&Left))r.left=snap(r.left,{int(b.left),int(b.right)+gutter});
        if(!grip||(grip&Top))r.top=snap(r.top,{int(b.top),int(b.bottom)+gutter});
        if(!grip||(grip&Right)){
            int edge=snap(grip?r.right:r.left+w,{int(b.right),int(b.left)-gutter});
            if(grip)r.right=edge;else r.left=edge-w;
        }
        if(!grip||(grip&Bottom)){
            int edge=snap(grip?r.bottom:r.top+h,{int(b.bottom),int(b.top)-gutter});
            if(grip)r.bottom=edge;else r.top=edge-h;
        }
    }
    if(!grip){
        r.left=clamp<LONG>(snap(r.left,{int(work.left),int(work.right-w)}),work.left,work.right-w);
        r.top=clamp<LONG>(snap(r.top,{int(work.top),int(work.bottom-h)}),work.top,work.bottom-h);
        r.right=r.left+w;r.bottom=r.top+h;
    }else{
        if(grip&Left)r.left=clamp<LONG>(snap(r.left,{int(work.left)}),work.left,r.right-minW);
        if(grip&Top)r.top=clamp<LONG>(snap(r.top,{int(work.top)}),work.top,r.bottom-minH);
        if(grip&Right)r.right=clamp<LONG>(snap(r.right,{int(work.right)}),r.left+minW,work.right);
        if(grip&Bottom)r.bottom=clamp<LONG>(snap(r.bottom,{int(work.bottom)}),r.top+minH,work.bottom);
    }
    return r;
}

struct Panel {
    HWND window=nullptr;
    int id=0;
    RECT rect{};
    wstring name;
    vector<int> items;
    int scroll=0,wheel=0;
    Hit hot;
    int columns()const{return max(1,(width(rect)-20)/78);}
    int viewport()const{return height(rect)-header-14;}
    int limit()const{return max(0,((int(items.size())+columns()-1)/columns())*rowHeight-viewport());}
    int thumb()const{return max(20,viewport()*viewport()/(viewport()+limit()));}
    int thumbY()const{return header+MulDiv(scroll,viewport()-thumb(),max(1,limit()));}
    Box tileBox(int n)const{
        float stride=(width(rect)-20.f)/columns();
        int row=n/columns();
        return {13+(n%columns())*stride,float(header+row*rowHeight-scroll+2),stride-6,rowHeight-5};
    }
    bool gridHit(POINT p)const{return p.y>=header&&p.y<header+viewport();}
    Hit hit(POINT p,bool paged)const{
        int w=width(rect),h=height(rect),x=p.x,y=p.y;
        int grip=(x<5?Left:x>=w-5?Right:0)|(y<5?Top:y>=h-5?Bottom:0);
        if(x>=w-20&&y>=h-20)grip=Right|Bottom;
        if(grip)return {Resize,grip};
        if(y<header){
            if(x>=w-39)return {More};
            if(x>=w-70)return {NewGroup};
            if(paged&&x>=w-116)return {Page};
            return {Title};
        }
        if(gridHit(p)){
            if(limit()&&x>=w-14)return {Scroll};
            int row=(y-header+scroll)/rowHeight;
            for(int n=row*columns();n<min(int(items.size()),(row+1)*columns());n++)
                if(tileBox(n).contains(float(x),float(y)))return {Tile,n};
        }
        return {};
    }
};
using Keys=std::set<wstring>;
struct Action {
    int source=-1,target=-1;
    Hit hit;
    POINT start{},last{};
    RECT original{},rubber{};
    Keys before;
    int firstScroll=0;
    bool dragged=false,docking=false,modified=false;
    Launcher launcher;
};
inline Action action;
inline Keys selected;
inline vector<Sheet> pages;
inline int current=0,revealId=-1;
inline std::map<int,Panel> panels;
inline bool dirty=true;
inline unsigned revision=0;
inline const DeskItem* itemAt(const Panel& p,int n){
    if(n<0||n>=int(p.items.size()))return nullptr;
    int i=p.items[n];
    return i<int(organizer.items.size())&&organizer.items[i].zone==p.id?&organizer.items[i]:nullptr;
}
inline void draw(Canvas& c,Panel& p){
    if(!c.valid)return;
    float w=float(width(p.rect)),h=float(height(p.rect));
    bool activeDrag=action.dragged&&action.source==p.id;
    bool target=action.target==p.id;
    bool pick=activeDrag&&action.hit.part==Tile;
    bool paged=pages.size()>1;
    unsigned ink=opt.dark?0xf9faff:0x14233a,dimInk=opt.dark?0xc9d3e2:0x46576e;
    c.round({0,0,w,h},19,opt.dark?0x1b283c:0xeff6ff,opt.dark?.89f:.91f);
    c.round({1,1,w-2,h-2},18,target||activeDrag?accent():0xffffff,
            target||activeDrag?1.f:(opt.dark?.30f:.85f),target||activeDrag?2.f:1.f);
    if(target)c.round({3,3,w-6,h-6},16,accent(),.12f);
    c.round({14,14,4,15},2,accent());
    float end=w-(paged?116:70);
    wstring count=to_wstring(p.items.size());
    float total=clamp(float(count.size())*8+12,26.f,48.f);
    if(end<122||pick)total=0;
    c.text(pick?L"移动 "+to_wstring(selected.size())+L" 项":p.name,{25,0,end-28-total,header},14,ink,600);
    if(total)c.text(count,{end-total,0,total,header},12,dimInk,400,1);
    if(paged){
        if(p.hot.part==Page)c.round({w-116,7,45,28},9,accent(),.15f);
        c.text(to_wstring(current+1)+L"/"+to_wstring(pages.size()),{w-116,6,45,30},12,ink,500,1);
    }
    for(auto part:{NewGroup,More}){
        Box b{part==NewGroup?w-69:w-38,7,28,28};
        if(p.hot.part==part)c.round(b,9,accent(),.16f);
        c.glyph(part==NewGroup?0xe710:0xe712,b,15,ink);
    }
    if(p.items.empty())c.text(L"将图标拖到这里",{8,header,w-16,float(p.viewport())},13,dimInk,400,1);
    c.rt->PushAxisAlignedClip(RectF(5,header,w-5,h-14),D2D1_ANTIALIAS_MODE_ALIASED);
    int first=(p.scroll/rowHeight)*p.columns();
    for(int i=first;i<int(p.items.size());++i){
        auto b=p.tileBox(i);
        if(b.y>=h-14)break;
        const DeskItem* item=itemAt(p,i);
        if(!item)continue;
        bool chosen=selected.count(item->id)!=0;
        bool hot=p.hot.part==Tile&&p.hot.index==i;
        if(chosen||hot)c.round(b,12,chosen?accent():ink,chosen?.20f:.09f);
        if(chosen)c.round(b,12,accent(),.82f,1.25f);
        organizer.icon(c,*item,{b.x+(b.w-40)/2,b.y+6,40,40});
        c.text(item->name,{b.x+2,b.y+48,b.w-4,21},12,ink,400,1);
    }
    if(activeDrag&&action.hit.part==Body){
        RECT r=action.rubber;
        Box rubber{float(r.left),float(r.top),float(width(r)),float(height(r))};
        c.round(rubber,2,accent(),.14f);c.round(rubber,2,accent(),.92f,1);
    }
    c.rt->PopAxisAlignedClip();
    if(p.limit())c.round({w-11,float(p.thumbY()),4,float(p.thumb())},2,dimInk,.50f);
    for(float d:{12.f,7.f})
        c.rt->DrawLine(Point2F(w-d-6,h-7),Point2F(w-6,h-7-d),c.ink(dimInk,.62f),1.45f);
}
inline bool paint(Panel& p){
    if(!p.window||revision!=organizer.revision)return false;
    p.scroll=clamp(p.scroll,0,p.limit());
    Canvas c(px(float(width(p.rect))),px(float(height(p.rect))),dpi);
    draw(c,p);auto q=pixels(p.rect);
    return c.present(p.window,q.x,q.y);
}
inline void paintAll(){for(auto& entry:panels)paint(entry.second);}
inline Panel* find(int id){
    auto i=panels.find(id);
    return i==panels.end()?nullptr:&i->second;
}
inline vector<wstring> selection(){return {selected.begin(),selected.end()};}
inline void failure(){
    MessageBoxW(host,L"操作未完成，分区或项目可能已经变化。请刷新后重试。",L"Aurora",MB_ICONWARNING|MB_OK);
}
inline void createGroup(const vector<wstring>& ids){
    wstring name;
    if(!zoneName(host,name)||stopping)return;
    int id=organizer.create(name);
    if(id<0){failure();return;}
    revealId=id;
    if(!ids.empty()&&!organizer.assign(ids,id))failure();
    selected.clear();
}
inline void flip(int offset){
    if(pages.size()<2)return;
    current=(current+int(pages.size())+offset)%int(pages.size());
    selected.clear();dirty=true;PostMessageW(host,msgOrganizer,0,0);
}
inline void context(Panel& p,POINT at,Hit hit){
    const int id=p.id;
    wstring name=p.name;
    auto item=itemAt(p,hit.part==Tile?hit.index:-1);
    if(item&&!selected.count(item->id))selected={item->id};
    if(!item&&hit.part==Body)selected.clear();
    const auto ids=selection();
    const auto groups=organizer.zones;
    paintAll();
    HMENU menu=CreatePopupMenu();
    if(!menu)return;
    if(item&&ids.size()==1)AppendMenuW(menu,MF_STRING,1,L"打开");
    if(!ids.empty()){
        HMENU moveTo=CreatePopupMenu();
        for(size_t i=0;i<groups.size();++i){
            wstring label;
            for(auto ch:groups[i].name){if(ch==L'&')label+=ch;label+=ch;}
            AppendMenuW(moveTo,MF_STRING,100+i,label.c_str());
        }
        auto label=L"移动 "+to_wstring(ids.size())+L" 项到";
        AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(moveTo),label.c_str());
        AppendMenuW(menu,MF_STRING,2,L"用所选项目新建分区…");
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    }
    AppendMenuW(menu,MF_STRING,3,L"新建空白分区…");
    if(id){
        AppendMenuW(menu,MF_STRING,4,L"重命名分区…");
        AppendMenuW(menu,MF_STRING,5,L"解散分区…");
    }
    AppendMenuW(menu,MF_STRING,6,L"选择分区内全部项目");
    if(pages.size()>1){
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        AppendMenuW(menu,MF_STRING,7,L"上一页分区");
        AppendMenuW(menu,MF_STRING,8,L"下一页分区");
    }
    inMenu=true;
    int result=TrackPopupMenuEx(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,at.x,at.y,host,nullptr);
    DestroyMenu(menu);inMenu=false;
    // The modal menu can dispatch model refreshes. Use captured stable IDs,
    // never references to the panel or indices into the live catalog.
    if(!result||stopping||!organizer.findZone(id))return;
    switch(result){
    case 1:if(!ids.empty()&&!organizer.launch(ids.front()))failure();break;
    case 2:createGroup(ids);break;
    case 3:createGroup({});break;
    case 4:if(zoneName(host,name)&&!organizer.rename(id,name))failure();break;
    case 5:
        if(MessageBoxW(host,(L"解散「"+name+L"」？\n项目将回到「待整理」，原文件和快捷方式保持不变。").c_str(),
                       L"Aurora",MB_ICONQUESTION|MB_OKCANCEL|MB_DEFBUTTON2)==IDOK&&!organizer.dissolve(id))failure();
        break;
    case 6:
        selected.clear();
        for(auto& entry:organizer.items)if(entry.zone==id)selected.insert(entry.id);
        paintAll();break;
    case 7:flip(-1);break;
    case 8:flip(1);break;
    default:
        if(result>=100&&result-100<int(groups.size())){
            if(organizer.assign(ids,groups[result-100].id))selected.clear();else failure();
        }
    }
}
inline LPCWSTR cursor(Hit hit){
    switch(hit.part){
    case Resize:
        if(hit.index==Left||hit.index==Right)return IDC_SIZEWE;
        if(hit.index==Top||hit.index==Bottom)return IDC_SIZENS;
        return hit.index==(Left|Top)||hit.index==(Right|Bottom)?IDC_SIZENWSE:IDC_SIZENESW;
    case Title:return IDC_SIZEALL;
    case NewGroup:case Page:case More:return IDC_HAND;
    default:return IDC_ARROW;
    }
}
inline void start(Panel& p,POINT at,Hit hit,bool control){
    if(action.source>=0)return;
    action.source=p.id;action.start=action.last=at;action.original=p.rect;
    action.hit=hit;action.modified=control;action.before=selected;action.firstScroll=p.scroll;
    if(hit.part==Tile){
        auto item=itemAt(p,hit.index);
        if(item){
            if(control&&selected.count(item->id))selected.erase(item->id);
            else {
                if(!control&&!selected.count(item->id))selected.clear();
                selected.insert(item->id);
            }
        }
    }else if(hit.part==Body&&!control)selected.clear();
    else if(hit.part==Scroll){
        int y=local(p.rect,at).y;
        if(y<p.thumbY()||y>=p.thumbY()+p.thumb())
            p.scroll=clamp(MulDiv(y-header-p.thumb()/2,p.limit(),p.viewport()-p.thumb()),0,p.limit());
        action.firstScroll=p.scroll;
    }
    SetCapture(p.window);
    // NOACTIVATE windows can lose out-of-bounds moves even with capture.
    SetTimer(p.window,dragTimerId,16,nullptr);
    if(hit.part==Body||hit.part==Tile)paintAll();else paint(p);
}
inline void marquee(Panel& p,POINT here){
    auto a=local(p.rect,action.start),b=local(p.rect,here);
    a.y+=action.firstScroll-p.scroll;
    RECT r{min(a.x,b.x),min(a.y,b.y),max(a.x,b.x),max(a.y,b.y)};
    action.rubber=r;
    selected=action.modified?action.before:Keys{};
    for(int i=0;i<int(p.items.size());++i){
        auto tile=p.tileBox(i);
        if(tile.x+6>=r.right||tile.y+4>=r.bottom||tile.x+tile.w-6<=r.left||tile.y+tile.h-4<=r.top)continue;
        if(auto item=itemAt(p,i))selected.insert(item->id);
    }
}
inline void moveItems(Panel& p,POINT at){
    int target=-1;
    HWND window=WindowFromPoint(at);
    for(auto& pair:panels)if(pair.second.window==window&&pair.first!=p.id)target=pair.first;
    if(target!=action.target){
        auto old=find(action.target);action.target=target;
        if(old)paint(*old);
        if(auto panel=find(target))paint(*panel);
    }
    // Limit the drag to virtual membership and the Dock. Never hand files to
    // an arbitrary drop target or move them on disk.
    if(selected.size()==1&&!action.docking&&!gesture.busy()&&!blocked&&!locked&&!revealed&&
       (inside(edge,at,4)||inside(dock,at))){
        auto item=itemAt(p,action.hit.index);
        if(item&&!item->path.empty()&&launcherFromFile(item->path,action.launcher)){
            beginExternal();action.docking=true;
        }
    }
    if(action.docking&&gesture.external)positionDrag(at);
    bool allowed=target>=0||(action.docking&&gesture.external&&gesture.gap>=0);
    SetCursor(LoadCursorW(nullptr,allowed?IDC_ARROW:IDC_NO));
}
inline void motion(Panel& p,POINT at){
    auto hit=action.hit;
    if(at.x==action.last.x&&at.y==action.last.y)return;
    action.last=at;
    int dx=int(std::round((at.x-action.start.x)/dpi));
    int dy=int(std::round((at.y-action.start.y)/dpi));
    if(!action.dragged){
        if(abs(dx)<4&&abs(dy)<4&&hit.part!=Scroll)return;
        action.dragged=true;p.hot={};
        if(hit.part==Tile){
            if(auto item=itemAt(p,hit.index))selected.insert(item->id);
        }
        paint(p);
    }
    if(hit.part==Title||hit.part==Resize){
        int grip=hit.part==Title?0:hit.index;
        auto& page=pages[current];
        RECT r=adjusted(action.original,area(),page,p.id,dx,dy,grip);
        if(!fits(page,r,p.id)||EqualRect(&r,&p.rect))return;
        p.rect=r;
        if(grip)paint(p);
        else{
            auto q=pixels(r);
            SetWindowPos(p.window,nullptr,q.x,q.y,0,0,SWP_NOACTIVATE|SWP_NOZORDER|SWP_NOSIZE);
        }
    }else if(hit.part==Tile)moveItems(p,at);
    else if(hit.part==Body){marquee(p,at);paint(p);}
    else if(hit.part==Scroll){
        p.scroll=action.firstScroll+MulDiv(dy,p.limit(),max(1,p.viewport()-p.thumb()));
        paint(p);
    }
}
inline void finish(bool cancel,POINT at={}){
    auto panel=find(action.source);
    if(!panel)return;
    auto& p=*panel;
    if(!cancel)motion(p,at);
    auto a=move(action);action={};
    KillTimer(p.window,dragTimerId);
    if(GetCapture()==p.window)ReleaseCapture();
    bool pin=a.docking&&gesture.external;
    int gap=pin?gesture.gap:-1;
    if(pin)endExternal();
    if(cancel){
        p.rect=a.original;p.scroll=a.firstScroll;
        selected=move(a.before);paintAll();return;
    }
    if(a.dragged&&(a.hit.part==Title||a.hit.part==Resize)){
        if(!organizer.place(p.id,p.rect)){
            p.rect=a.original;paint(p);failure();return;
        }
        for(auto& cell:pages[current])if(cell.id==p.id)cell.bounds=p.rect;
    }else if(a.dragged&&a.hit.part==Tile){
        if(gap>=0&&WindowFromPoint(at)==dock){
            Launcher finalItem;
            auto item=itemAt(p,a.hit.index);
            if(item&&launcherFromFile(item->path,finalItem)&&a.launcher.same(finalItem)&&tryPin(finalItem,gap))reloadDock();
        }else if(a.target>=0&&find(a.target)&&WindowFromPoint(at)==find(a.target)->window){
            if(organizer.assign(selection(),a.target))selected.clear();else failure();
        }
    }else if(!a.dragged){
        auto up=p.hit(local(p.rect,at),pages.size()>1);
        if(a.hit.part==up.part&&WindowFromPoint(at)==p.window){
            if(up.part==NewGroup){createGroup({});return;}
            if(up.part==More){context(p,at,up);return;}
            if(up.part==Page){flip(1);return;}
            if(up.part==Tile&&!a.modified&&up.index==a.hit.index)
                if(auto item=itemAt(p,up.index))selected={item->id};
        }
    }
    paintAll();
}
inline bool stacking=false;
inline LRESULT CALLBACK procedure(HWND w,UINT message,WPARAM wp,LPARAM lp){
    if(message==WM_NCCREATE){
        auto data=reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(data->lpCreateParams));
    }
    auto panel=reinterpret_cast<Panel*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    if(!panel)return DefWindowProcW(w,message,wp,lp);
    auto& p=*panel;
    POINT at{};GetCursorPos(&at);
    auto hit=p.hit(local(p.rect,at),pages.size()>1);
    bool owns=action.source==p.id;
    switch(message){
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_CLOSE:return 0;
    case WM_WINDOWPOSCHANGING:{
        auto pos=reinterpret_cast<WINDOWPOS*>(lp);
        pos->flags|=SWP_NOACTIVATE;
        if(!stacking)pos->flags|=SWP_NOZORDER;
        break;
    }
    case WM_SETCURSOR:
        SetCursor(LoadCursorW(nullptr,cursor(owns?action.hit:hit)));return TRUE;
    case WM_MOUSEMOVE:
        if(owns)motion(p,at);
        else if(action.source<0){
            track(w);
            if(hit.part!=p.hot.part||hit.index!=p.hot.index){p.hot=hit;paint(p);}
        }
        return 0;
    case WM_MOUSELEAVE:
        if(!owns){p.hot={};paint(p);}
        return 0;
    case WM_LBUTTONDBLCLK:
        if(hit.part==Tile&&revision==organizer.revision){
            auto item=itemAt(p,hit.index);
            if(item&&selected.count(item->id)){
                wstring key=item->id;
                if(!organizer.launch(key))failure();
            }
        }
        return 0;
    case WM_LBUTTONDOWN:
        if(revision==organizer.revision)start(p,at,hit,(wp&MK_CONTROL)!=0);
        return 0;
    case WM_LBUTTONUP:
        if(owns)finish(false,at);
        return 0;
    case WM_RBUTTONUP:
        if(action.source<0&&revision==organizer.revision)context(p,at,hit);
        return 0;
    case WM_MOUSEWHEEL:
        if(action.source<0){
            p.wheel+=GET_WHEEL_DELTA_WPARAM(wp);
            int steps=p.wheel/WHEEL_DELTA;p.wheel%=WHEEL_DELTA;
            if(!steps)return 0;
            if(GET_KEYSTATE_WPARAM(wp)&MK_CONTROL){flip(steps>0?-1:1);return 0;}
            p.scroll=clamp(p.scroll-steps*rowHeight,0,p.limit());
            p.hot=p.hit(local(p.rect,at),pages.size()>1);paint(p);
        }
        return 0;
    case WM_TIMER:
        if(owns&&wp==dragTimerId){
            if(GetAsyncKeyState(VK_ESCAPE)&0x8000)finish(true);
            else if(!(GetAsyncKeyState(VK_LBUTTON)&0x8000))finish(false,at);
            else motion(p,at);
        }
        return 0;
    case WM_CAPTURECHANGED:case WM_CANCELMODE:
        if(owns)finish(true);
        return 0;
    }
    return DefWindowProcW(w,message,wp,lp);
}
inline HWND make(Panel& panel){
    WNDCLASSW wc{};
    wc.lpfnWndProc=procedure;wc.lpszClassName=windowClass;wc.style=CS_DBLCLKS;
    wc.hInstance=GetModuleHandleW(nullptr);
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return nullptr;
    return CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_LAYERED,windowClass,L"Aurora Desktop",
                           WS_POPUP,0,0,1,1,nullptr,nullptr,wc.hInstance,&panel);
}
inline HWND desktopLayer(){
    HWND shell=GetShellWindow();
    if(!shell||FindWindowExW(shell,nullptr,L"SHELLDLL_DefView",nullptr))return shell;
    // Explorer may move its desktop view between Progman and a WorkerW.
    for(HWND worker=nullptr;(worker=FindWindowExW(nullptr,worker,L"WorkerW",nullptr));)
        if(processOf(worker)==processOf(shell)&&IsWindowVisible(worker)&&
           FindWindowExW(worker,nullptr,L"SHELLDLL_DefView",nullptr))return worker;
    return shell;
}
inline bool stack(HWND layer){
    if(!layer)return false;
    // Hidden windows still participate in the Z order. In particular the
    // inbox may already be immediately before the desktop after recreation.
    // Never use a panel as its own insert-after target.
    bool visible=true;
    for(auto& entry:panels){
        HWND w=entry.second.window;
        if(!IsWindow(w))return false;
        if(!IsWindowVisible(w)||IsIconic(w))visible=false;
    }
    HWND anchor=GetWindow(layer,GW_HWNDPREV);
    size_t contiguous=0;
    while(anchor&&contiguous<panels.size()&&std::any_of(panels.begin(),panels.end(),
          [anchor](const auto& entry){return entry.second.window==anchor;})){
        anchor=GetWindow(anchor,GW_HWNDPREV);++contiguous;
    }
    if(visible&&contiguous==panels.size())return true;
    // Stay immediately above the desktop, never above application windows.
    // Do not attach our input queue or DPI context to Explorer via SetParent.
    if(!anchor||(GetWindowLongPtrW(anchor,GWL_EXSTYLE)&WS_EX_TOPMOST))anchor=HWND_TOP;
    bool ok=true;
    stacking=true;
    for(auto& entry:panels){
        HWND w=entry.second.window;
        if(!SetWindowPos(w,anchor,0,0,0,0,SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOMOVE)){
            // An elevated window (e.g. Task Manager) immediately above Progman
            // rejects SetWindowPos via UIPI. Walk upward to a valid anchor or
            // fall back to HWND_TOP without tearing down desktop zones.
            bool placed=false;
            HWND probe=anchor;
            for(int step=0;step<32&&probe&&probe!=HWND_TOP&&probe!=HWND_BOTTOM;++step){
                probe=GetWindow(probe,GW_HWNDPREV);
                if(!probe||(GetWindowLongPtrW(probe,GWL_EXSTYLE)&WS_EX_TOPMOST)){probe=HWND_TOP;break;}
                if(probe==w)continue;
                if(SetWindowPos(w,probe,0,0,0,0,SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOMOVE)){placed=true;break;}
            }
            if(!placed)placed=SetWindowPos(w,HWND_TOP,0,0,0,0,SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOMOVE)!=FALSE;
            if(!placed)ok=false;
        }
        anchor=w;
    }
    stacking=false;
    // Show separately even when positioning was a no-op. The window proc
    // keeps SWP_NOZORDER set during ShowWindow so apps stay above the panels.
    for(auto& entry:panels){
        HWND w=entry.second.window;
        if(!IsWindowVisible(w)||IsIconic(w))ShowWindow(w,SW_SHOWNOACTIVATE);
        if(!IsWindowVisible(w)||IsIconic(w))ok=false;
    }
    return ok;
}
inline void clear(){
    finish(true);
    for(auto& entry:panels)if(entry.second.window)DestroyWindow(entry.second.window);
    panels.clear();pages.clear();selected.clear();dirty=true;
    current=0;revealId=-1;
}
inline bool apply(HWND layer=desktopLayer()){
    static RECT previous{};
    static float scale=0;
    static unsigned color=0;
    RECT work=area();
    if(width(work)<minW||height(work)<minH||organizer.zones.empty())return false;
    bool resized=!EqualRect(&previous,&work)||scale!=dpi;
    unsigned theme=accent()|(opt.dark?0x1000000u:0u);
    if(!dirty&&!resized&&revision==organizer.revision&&color==theme)return stack(layer);
    if(action.source>=0)finish(true);
    previous=work;scale=dpi;color=theme;revision=organizer.revision;
    pages=plan(organizer.zones,work);
    current=clamp(current,0,int(pages.size())-1);
    if(revealId>=0){
        for(int i=0;i<int(pages.size());++i)for(auto& cell:pages[i])if(cell.id==revealId)current=i;
        revealId=-1;
    }
    auto& visible=pages[current];
    for(auto it=panels.begin();it!=panels.end();){
        if(std::any_of(visible.begin(),visible.end(),[&](const Cell& c){return c.id==it->first;})){++it;continue;}
        DestroyWindow(it->second.window);it=panels.erase(it);
    }
    for(auto& cell:visible){
        auto& p=panels[cell.id];
        auto& zone=*organizer.findZone(cell.id);
        p.id=cell.id;p.name=zone.name;p.rect=cell.bounds;p.items.clear();p.hot={};
        if(!p.window)p.window=make(p);
        if(!p.window)return false;
        if(IsRectEmpty(&zone.bounds)&&!organizer.place(cell.id,p.rect))return false;
    }
    Keys kept;
    for(int i=0;i<int(organizer.items.size());++i){
        auto& item=organizer.items[i];
        if(auto p=find(item.zone)){
            p->items.push_back(i);
            if(selected.count(item.id))kept.insert(item.id);
        }
    }
    selected=move(kept);
    for(auto& entry:panels)if(!paint(entry.second))return false;
    dirty=false;
    return stack(layer);
}
}
inline void invalidateZones(){ZoneUI::dirty=true;}
inline void closeZones(){ZoneUI::clear();}
inline bool syncZones(bool show){
    if(!show){closeZones();return true;}
    if(ZoneUI::apply())return true;
    closeZones();return false;
}

template<class F> void checkZones(F expect){
    using namespace ZoneUI;
    RECT work{14,40,1040,674};
    vector<DeskZone> groups{{0,L"待整理"},{3,L"开发工具"},{7,L"日常应用"}};
    auto layout=plan(groups,work);
    bool normal=layout.size()==1&&layout[0].size()==3;
    for(auto& sheet:layout)for(auto& c:sheet)normal=normal&&fits(sheet,c.bounds,c.id);
    expect(normal,L"desktop zones default nonoverlapping layout");
    Sheet sheet{{0,{14,40,350,410}},{3,{410,40,670,250}}};
    auto snapTo=adjusted(sheet[1].bounds,work,sheet,3,-45,4,0);
    auto resizeTo=adjusted(sheet[1].bounds,work,sheet,3,500,500,Right|Bottom);
    auto tiny=adjusted(sheet[1].bounds,work,sheet,3,500,500,Left|Top);
    expect(snapTo.left==362&&snapTo.top==40&&fits(sheet,snapTo,3)&&
           !fits(sheet,sheet[0].bounds,3),L"desktop zones alignment and collision");
    expect(resizeTo.right==work.right&&resizeTo.bottom==work.bottom&&width(tiny)==minW&&height(tiny)==minH,
           L"desktop zone edge resize bounded");
    groups[1].bounds={2800,406,3200,1000};
    auto compact=plan(groups,{10,40,310,242});
    expect(compact.size()==3&&compact[1].front().id==3&&compact[2].front().id==7&&
           compact[1].front().bounds.right<=310&&groups[1].bounds.left==2800,L"desktop zones overflow and display reflow");
    Panel p;p.name=L"待整理";p.rect={0,0,336,368};p.items.assign(85,-1);
    auto first=p.hit({38,72},false);p.scroll=p.limit();auto last=p.tileBox(84);
    auto hit=p.hit({LONG(last.x+12),LONG(last.y+12)},false);
    expect(first.part==Tile&&first.index==0&&hit.part==Tile&&hit.index==84&&
           p.hit({333,365},false).part==Resize,L"desktop zone scroll from first to last item");
    p.items.clear();
    Canvas check(504,552,1.5f);draw(check,p);
    expect(check.png(stateDir+L"\\zone.png"),L"desktop zone empty state at 150 percent");
}
