#pragma once
#include <commctrl.h>
#include <atomic>
#include "tray_uia.hpp"

void paintBar();
void reveal(bool focus=true);

namespace TrayIcons {
// Windows 11 keeps icon *candidates* here. Old registry entries are not
// evidence that an app is running. Require a live match in Explorer every
// time, including just before invoking a button. Never change shell settings.
struct Key {
    HKEY h=nullptr;
    Key(HKEY parent,const wchar_t* sub){RegOpenKeyExW(parent,sub,0,KEY_QUERY_VALUE|KEY_ENUMERATE_SUB_KEYS,&h);}
    ~Key(){if(h)RegCloseKey(h);}
    Key(const Key&)=delete;
    wstring str(const wchar_t* name)const{
        wchar_t buf[1024]{};DWORD length=sizeof(buf);
        if(RegGetValueW(h,nullptr,name,RRF_RT_REG_SZ,nullptr,buf,&length))return {};
        return buf;
    }
    vector<BYTE> png()const{
        DWORD size=0;
        if(RegGetValueW(h,nullptr,L"IconSnapshot",RRF_RT_REG_BINARY,nullptr,nullptr,&size)||size<24||size>262144)return {};
        vector<BYTE> raw(size);
        if(RegGetValueW(h,nullptr,L"IconSnapshot",RRF_RT_REG_BINARY,nullptr,raw.data(),&size)||size!=raw.size())return {};
        return raw;
    }
};
wstring executable(wstring path){
    if(!path.empty()&&path.front()==L'{'){
        auto end=path.find(L'}');
        GUID id{};PWSTR prefix=nullptr;
        if(end==wstring::npos||FAILED(CLSIDFromString(path.substr(0,end+1).c_str(),&id))||
           FAILED(SHGetKnownFolderPath(id,KF_FLAG_DONT_VERIFY,nullptr,&prefix)))return {};
        path=wstring(prefix)+path.substr(end+1);CoTaskMemFree(prefix);
    }
    return lower(path);
}
struct Owners {
    std::map<DWORD,wstring> path;
    std::map<wstring,vector<HWND>> byExe;
    static BOOL CALLBACK collect(HWND hwnd,LPARAM param){
        auto& self=*reinterpret_cast<Owners*>(param);
        DWORD id=processOf(hwnd);
        if(!id||id==GetCurrentProcessId())return TRUE;
        auto p=self.path.emplace(id,L"");
        if(p.second)p.first->second=lower(processPath(hwnd));
        if(!p.first->second.empty())self.byExe[p.first->second].push_back(hwnd);
        return TRUE;
    }
    void enumerate(){
        EnumWindows(collect,LPARAM(this));
        // Many tray-only apps own a message window, not a top-level frame.
        HWND w=nullptr;
        for(int i=0;i<4096&&(w=FindWindowExW(HWND_MESSAGE,w,nullptr,nullptr));++i)collect(w,LPARAM(this));
    }
};
struct Icon {
    wstring key,label,tip;
    NOTIFYICONIDENTIFIER id{sizeof(NOTIFYICONIDENTIFIER)};
    RECT rect{};
    vector<BYTE> image;
    bool operator==(const Icon& b)const{
        return key==b.key&&label==b.label&&tip==b.tip&&image==b.image&&
               id.hWnd==b.id.hWnd&&id.uID==b.id.uID&&IsEqualGUID(id.guidItem,b.id.guidItem);
    }
    bool locate(){return Shell_NotifyIconGetRect(&id,&rect)==S_OK;}
};
vector<Icon> enumerate(){
    vector<Icon> out;
    Key root(HKEY_CURRENT_USER,L"Control Panel\\NotifyIconSettings");
    if(!root.h||!tray())return out;
    Owners owners;owners.enumerate();
    for(DWORD i=0;i<4096;i++){
        wchar_t name[256];DWORD len=256;
        auto rc=RegEnumKeyExW(root.h,i,name,&len,nullptr,nullptr,nullptr,nullptr);
        if(rc==ERROR_NO_MORE_ITEMS)break;
        if(rc)continue;
        Key key(root.h,name);
        if(!key.h)continue;
        Icon icon;icon.key=name;
        wstring path=executable(key.str(L"ExecutablePath"));
        wstring guid=key.str(L"IconGuid");
        if(!guid.empty()){
            if(FAILED(CLSIDFromString(guid.c_str(),&icon.id.guidItem))||!icon.locate())continue;
        }else{
            DWORD uid=0,bytes=sizeof(uid);
            if(RegGetValueW(key.h,nullptr,L"UID",RRF_RT_REG_DWORD,nullptr,&uid,&bytes))continue;
            auto windows=owners.byExe.find(path);
            if(windows==owners.byExe.end())continue;
            icon.id.uID=uid;
            bool live=false;
            for(HWND w:windows->second){
                icon.id.hWnd=w;
                if(icon.locate()){live=true;break;}
            }
            if(!live)continue;
        }
        icon.image=key.png();if(icon.image.empty())continue;
        icon.label=key.str(L"InitialTooltip");
        if(icon.label.empty())icon.label=leaf(path);
        if(icon.label.empty())continue;
        out.push_back(move(icon));
    }
    return out;
}
// An overflow icon can share the chevron's rectangle with every other
// collapsed icon. Only let a unique match select a target, never its index.
int match(const vector<Icon>& icons,const wstring& name,RECT box,bool notification){
    int byName=-1,byPosition=-1;
    for(int i=0;i<int(icons.size());i++){
        auto& icon=icons[i];auto& r=icon.rect;
        if(!name.empty()&&(icon.label==name||icon.tip==name))byName=byName==-1?i:-2;
        if(notification&&!IsRectEmpty(&r)&&PtInRect(&box,{(r.left+r.right)/2,(r.top+r.bottom)/2}))
            byPosition=byPosition==-1?i:-2;
    }
    if(byPosition>=0&&byName>=0&&byPosition!=byName)return -1;
    return byPosition>=0?byPosition:byName;
}
struct Request {
    wstring key;
    bool right=false;
    ULONGLONG expires=0;
    POINT origin{};
    HWND foreground=nullptr;
    unsigned serial=0;
};
std::atomic<unsigned> latest{0};
bool valid(const Request& request){
    if(testing||request.serial!=latest.load()||GetTickCount64()>=request.expires)return false;
    HWND front=GetForegroundWindow();
    return front&&(front==request.foreground||front==tray()||front==UIA::Client::overflow());
}
POINT middle(RECT r){return {(r.left+r.right)/2,(r.top+r.bottom)/2};}
bool nativeAt(HWND owner,POINT pt){
    return owner&&IsWindowVisible(owner)&&processOf(owner)==processOf(GetShellWindow())&&
        GetAncestor(WindowFromPoint(pt),GA_ROOT)==owner;
}
bool shared(const vector<Icon>& list,const Icon& icon){
    for(auto& other:list)if(other.key!=icon.key&&PtInRect(&other.rect,middle(icon.rect)))return true;
    return false;
}
// XAML tray buttons do not consistently implement ShowContextMenu. Only
// forward a user's gesture over a freshly resolved native Explorer button.
// Never click a saved screen position, an ambiguous icon or a covered popup.
bool nativeClick(const Request& request,HWND owner,RECT box,Icon& icon,bool chevron){
    POINT dest=middle(box),before{};
    auto ready=[&](){
        return valid(request)&&
            (!chevron||!IsWindowVisible(UIA::Client::overflow()))&&
            !(GetAsyncKeyState(VK_LBUTTON)&0x8000)&&!(GetAsyncKeyState(VK_RBUTTON)&0x8000)&&
            !(GetAsyncKeyState(VK_ESCAPE)&0x8000)&&icon.locate()&&EqualRect(&icon.rect,&box)&&
            nativeAt(owner,dest);
    };
    if(!GetCursorPos(&before)||abs(before.x-request.origin.x)>16||abs(before.y-request.origin.y)>16||
       !ready()||!SetCursorPos(dest.x,dest.y))return false;
    auto stillHere=[&](){POINT p;return GetCursorPos(&p)&&p.x==dest.x&&p.y==dest.y;};
    bool right=!chevron&&request.right;
    bool sent=false;
    if(ready()&&stillHere()&&valid(request)){
        INPUT clicks[2]{};
        clicks[0].type=clicks[1].type=INPUT_MOUSE;
        bool secondary=right!=bool(GetSystemMetrics(SM_SWAPBUTTON));
        clicks[0].mi.dwFlags=secondary?MOUSEEVENTF_RIGHTDOWN:MOUSEEVENTF_LEFTDOWN;
        clicks[1].mi.dwFlags=secondary?MOUSEEVENTF_RIGHTUP:MOUSEEVENTF_LEFTUP;
        sent=SendInput(2,clicks,sizeof(INPUT))==2;
    }
    if((!right||!sent)&&stillHere())SetCursorPos(before.x,before.y);
    return sent;
}
bool invokeButton(UIA::Client& ui,vector<Icon>& list,Icon& icon,const Request& request,HWND owner){
    if(!IsWindowVisible(owner)||!icon.locate())return false;
    const bool unique=!shared(list,icon)&&nativeAt(owner,middle(icon.rect));
    if(unique&&owner==ui.overflow()&&request.right&&nativeClick(request,owner,icon.rect,icon,false))return true;
    Com<UIA::IUIAutomationElement> target;
    RECT chosen{};
    bool duplicate=false;
    ui.buttons(owner,ui.filter,[&](UIA::IUIAutomationElement* e){
        auto cls=ui.property(e,UIA_ClassNamePropertyId);
        if(cls==L"SystemTray.ChevronIconView")return;
        auto box=ui.box(e);
        if(!nativeAt(owner,middle(box)))return;
        bool view=cls==L"SystemTray.NotifyIconView"||ui.property(e,UIA_AutomationIdPropertyId)==L"NotifyItemIcon";
        int i=match(list,ui.property(e,UIA_NamePropertyId),box,view);
        if(i<0||list[i].key!=icon.key)return;
        if(target){if(!EqualRect(&chosen,&box))duplicate=true;return;}
        chosen=box;e->AddRef();target.p=e;
    });
    if(!valid(request)||duplicate||!icon.locate())return false;
    bool verified=target&&nativeAt(owner,middle(chosen))&&
        (!unique||PtInRect(&chosen,middle(icon.rect)));
    bool direct=unique&&(verified||owner==ui.overflow())&&!shared(list,icon)&&nativeAt(owner,middle(icon.rect));
    if(verified&&!request.right&&ui.invoke(target,false))return true;
    if(direct&&nativeClick(request,owner,icon.rect,icon,false))return true;
    return verified&&request.right&&valid(request)&&ui.invoke(target,true);
}
constexpr UINT updateMsg=WM_APP+183;
constexpr UINT_PTR tipTimer=182;
// Keep Explorer, COM and registry access off the UI thread. The UI owns all
// rendering objects. Posted notifications carry no pointers or shell data.
struct Reader {
    SRWLOCK lock=SRWLOCK_INIT;
    Handle cancel{CreateEventW(nullptr,TRUE,FALSE,nullptr)},wake{CreateEventW(nullptr,FALSE,FALSE,nullptr)};
    HWND recipient=nullptr;
    Request next;
    vector<Icon> result;
    UINT generation=0;
    void dispatch(const Request& request,vector<Icon>& list){
        auto pos=std::find_if(list.begin(),list.end(),[&](const Icon& i){return i.key==request.key;});
        if(pos==list.end()||!valid(request))return;
        UIA::Client ui;
        ui.init();
        auto refresh=[&](){
            for(auto& i:list)if(!i.locate())i.rect={};
            return !IsRectEmpty(&pos->rect);
        };
        auto pause=[&](){return WaitForSingleObject(cancel,40)==WAIT_TIMEOUT&&valid(request);};
        // Wait for Explorer's asynchronous show and auto-hide animation. A
        // collapsed icon points at the chevron, not its own button.
        for(int n=0;n<15&&valid(request);++n){
            if(refresh()&&(nativeAt(tray(),middle(pos->rect))||nativeAt(ui.overflow(),middle(pos->rect))))break;
            if(!pause())return;
        }
        if(!valid(request)||!refresh())return;
        if(!shared(list,*pos)&&nativeAt(tray(),middle(pos->rect))&&invokeButton(ui,list,*pos,request,tray()))return;
        if(!IsWindowVisible(ui.overflow())){
            if(!valid(request))return;
            if(!ui.expand([&]{return valid(request);})&&!IsWindowVisible(ui.overflow())){
                if(!refresh()||!shared(list,*pos)||!nativeClick(request,tray(),pos->rect,*pos,true))return;
            }
        }
        for(int n=0;n<18&&pause();++n){
            HWND flyout=ui.overflow();
            if(!IsWindowVisible(flyout)||!refresh())continue;
            if(nativeAt(flyout,middle(pos->rect))&&!shared(list,*pos)){
                RECT stable=pos->rect;
                if(!pause()||!refresh()||!EqualRect(&stable,&pos->rect))continue;
                invokeButton(ui,list,*pos,request,flyout);return;
            }
            // Some builds still report the shared rectangle even while open.
            // Require an exact, unique accessible name in that case.
            if(n>=8){invokeButton(ui,list,*pos,request,flyout);return;}
        }
    }
    void loop(){
        HANDLE events[]={cancel,wake};
        for(;;){
            AcquireSRWLockExclusive(&lock);
            Request request=move(next);next={};auto version=generation;
            ReleaseSRWLockExclusive(&lock);
            if(WaitForSingleObject(cancel,0)==WAIT_OBJECT_0)break;
            auto icons=enumerate();
            if(WaitForSingleObject(cancel,0)==WAIT_OBJECT_0)break;
            if(!request.key.empty())dispatch(request,icons);
            AcquireSRWLockExclusive(&lock);
            if(version==generation&&recipient&&result!=icons){
                result=move(icons);PostMessageW(recipient,updateMsg,0,0);
            }
            ReleaseSRWLockExclusive(&lock);
            if(WaitForMultipleObjects(2,events,FALSE,4000)==WAIT_OBJECT_0)break;
        }
    }
    static DWORD WINAPI entry(void* param){
        std::unique_ptr<std::shared_ptr<Reader>> own(static_cast<std::shared_ptr<Reader>*>(param));
        if(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))){
            (*own)->loop();CoUninitialize();
        }
        return 0;
    }
};
std::shared_ptr<Reader> reader;
HANDLE thread=nullptr;
vector<Icon> icons;
std::map<wstring,Com<IWICBitmap>> decoded;
HWND tip=nullptr;
int hot=-1;
wstring pressed,hoverText;
int selectedByRight=0;
HMENU moreMenu=nullptr;
struct Layout {
    float left;
    static constexpr float pitch=26.f;
    int shown;
    bool more;
    Layout(float width,bool logo,int n):left(logo?46.f:6.f){
        int slots=max(0,int((width/2.f-126.f-left)/pitch));
        more=slots>0&&n>slots;
        shown=more?slots-1:min(n,slots);
    }
    int hit(float x)const{
        if(x<left)return -1;
        int j=int((x-left)/pitch);
        return j<shown+int(more)?j:-1;
    }
};
Layout layout(){return Layout((barRect.right-barRect.left)/dpi,opt.logo,int(icons.size()));}
IWICBitmap* image(const Icon& icon){
    auto& dst=decoded[icon.key];
    if(!dst){
        Com<IWICStream> source;Com<IWICBitmapDecoder> decoder;Com<IWICBitmapFrameDecode> frame;
        Com<IWICFormatConverter> convert;
        UINT w=0,h=0;
        if(icon.image.empty()||FAILED(wic->CreateStream(source.put()))||
           FAILED(source->InitializeFromMemory(const_cast<BYTE*>(icon.image.data()),DWORD(icon.image.size())))||
           FAILED(wic->CreateDecoderFromStream(source,nullptr,WICDecodeMetadataCacheOnDemand,decoder.put()))||
           FAILED(decoder->GetFrame(0,frame.put()))||FAILED(frame->GetSize(&w,&h))||!w||!h||w>256||h>256||
           FAILED(wic->CreateFormatConverter(convert.put()))||
           FAILED(convert->Initialize(frame,GUID_WICPixelFormat32bppPBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom))||
           FAILED(wic->CreateBitmapFromSource(convert,WICBitmapCacheOnLoad,dst.put())))return nullptr;
    }
    return dst.p;
}
void draw(Canvas& c,float w,float h){
    Layout row(w,opt.logo,int(icons.size()));
    for(int i=0;i<row.shown+int(row.more);i++){
        float x=row.left+i*row.pitch;
        if(i==hot)c.round({x+1,2,row.pitch-2,h-4},6,accent(),.55f);
        if(i==row.shown)c.glyph(0xe712,{x,0,row.pitch,h},16,0xffffff);
        else c.drawSource(image(icons[i]),{x+(row.pitch-16)/2,(h-16)/2,16,16});
    }
}
wstring captionOf(const Icon& icon){
    return icon.tip.empty()?icon.label.substr(0,icon.label.find_first_of(L"\r\n")):icon.tip;
}
TOOLINFOW info(){
    TOOLINFOW ti{sizeof(ti)};ti.hwnd=bar;ti.uId=1;ti.uFlags=TTF_TRACK|TTF_ABSOLUTE;
    ti.lpszText=const_cast<wchar_t*>(hoverText.c_str());return ti;
}
void hover(int index){
    if(index==hot)return;
    hot=index;KillTimer(bar,tipTimer);
    auto ti=info();
    if(tip)SendMessageW(tip,TTM_TRACKACTIVATE,FALSE,LPARAM(&ti));
    if(index>=0)SetTimer(bar,tipTimer,365,nullptr);
}
void showTip(){
    KillTimer(bar,tipTimer);
    auto row=layout();
    if(!tip||hot<0||hot>=row.shown+int(row.more)||locked||blocked||!IsWindowVisible(bar))return;
    hoverText=hot==row.shown?L"更多后台应用":captionOf(icons[hot]);
    auto ti=info();
    SendMessageW(tip,TTM_UPDATETIPTEXTW,0,LPARAM(&ti));
    SendMessageW(tip,TTM_TRACKPOSITION,0,MAKELPARAM(barRect.left+px(row.left+hot*row.pitch),barRect.bottom+px(5)));
    SendMessageW(tip,TTM_TRACKACTIVATE,TRUE,LPARAM(&ti));
}
void request(const wstring& key,bool right){
    if(!reader||locked||blocked||stopping||testing)return;
    if(active)reveal(false);
    Request what{key,right,GetTickCount64()+2500};
    if(!GetCursorPos(&what.origin))return;
    what.foreground=GetForegroundWindow();what.serial=++latest;
    AcquireSRWLockExclusive(&reader->lock);
    reader->next=move(what);
    ReleaseSRWLockExclusive(&reader->lock);
    SetEvent(reader->wake);
}
void popupRemaining(int start){
    if(moreMenu||start>=int(icons.size()))return;
    HMENU menu=CreatePopupMenu();if(!menu)return;
    vector<wstring> keys;vector<HBITMAP> images;
    for(int i=start;i<int(icons.size());i++){
        auto text=captionOf(icons[i]);
        std::replace(text.begin(),text.end(),L'&',L'＆');
        for(auto& c:text)if(c<L' ')c=L' ';
        if(text.size()>66)text=text.substr(0,65)+L"…";
        MENUITEMINFOW mi{sizeof(mi)};mi.fMask=MIIM_ID|MIIM_STRING;
        mi.wID=UINT(keys.size()+1);mi.dwTypeData=text.data();
        Canvas item(px(18),px(18),dpi);
        if(item.drawSource(image(icons[i]),{1,1,16,16})&&item.end()){
            SelectObject(item.dc,item.prev);item.prev=nullptr;
            images.push_back(item.bitmap);item.bitmap=nullptr;
            mi.fMask|=MIIM_BITMAP;mi.hbmpItem=images.back();
        }
        if(InsertMenuItemW(menu,mi.wID-1,TRUE,&mi))keys.push_back(icons[i].key);
    }
    inMenu=true;moreMenu=menu;selectedByRight=0;
    SetForegroundWindow(bar);
    int selected=TrackPopupMenuEx(menu,TPM_RETURNCMD|TPM_LEFTBUTTON,
        barRect.left+px(layout().left+start*Layout::pitch),barRect.bottom,bar,nullptr);
    DestroyMenu(menu);moreMenu=nullptr;inMenu=false;PostMessageW(bar,WM_NULL,0,0);
    for(auto image:images)DeleteObject(image);
    if(selectedByRight)selected=selectedByRight;
    if(selected>0&&selected<=int(keys.size()))request(keys[selected-1],selectedByRight!=0);
}
void receive(){
    if(!reader)return;
    AcquireSRWLockExclusive(&reader->lock);
    auto incoming=reader->result;
    ReleaseSRWLockExclusive(&reader->lock);
    decoded.clear();hover(-1);
    incoming.erase(std::remove_if(incoming.begin(),incoming.end(),[](const Icon& i){return !image(i);}),incoming.end());
    icons=move(incoming);paintBar();
}
bool message(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    if(!w||w!=bar||!reader)return false;
    switch(msg){
        case updateMsg:receive();return true;
        case WM_TIMER:if(wp==tipTimer){showTip();return true;}return false;
        case WM_SHOWWINDOW:if(wp)return false;++latest;[[fallthrough]];
        case WM_CANCELMODE:case WM_MOUSELEAVE:hover(-1);pressed.clear();return false;
        case WM_MENURBUTTONUP:
            if(moreMenu&&HMENU(lp)==moreMenu){selectedByRight=int(wp)+1;EndMenu();return true;}
            return false;
        case WM_MOUSEMOVE:case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:case WM_LBUTTONUP:case WM_RBUTTONUP:break;
        default:return false;
    }
    auto row=layout();int hit=row.hit(GET_X_LPARAM(lp)/dpi);
    if(msg==WM_MOUSEMOVE){
        if(hit!=hot){hover(hit);paintBar();}
        return false;
    }
    wstring key=hit<0?L"":hit==row.shown?L"more":icons[hit].key;
    if(msg==WM_LBUTTONDOWN||msg==WM_RBUTTONDOWN){++latest;pressed=key;return hit>=0;}
    bool same=key==pressed,wasIcon=!pressed.empty();pressed.clear();
    if(!same||hit<0)return wasIcon||hit>=0;
    hover(-1);paintBar();
    if(hit==row.shown)popupRemaining(hit);
    else request(key,msg==WM_RBUTTONUP);
    return true;
}
void explorerRestarted(){
    if(!reader)return;
    AcquireSRWLockExclusive(&reader->lock);
    ++latest;++reader->generation;reader->next={};reader->result.clear();
    ReleaseSRWLockExclusive(&reader->lock);
    icons.clear();decoded.clear();hover(-1);pressed.clear();SetEvent(reader->wake);
}
void start(){
    if(reader)return;
    reader=std::make_shared<Reader>();reader->recipient=bar;
    if(!reader->cancel||!reader->wake){reader.reset();return;}
    auto data=new std::shared_ptr<Reader>(reader);
    thread=CreateThread(nullptr,0,Reader::entry,data,0,nullptr);
    if(!thread){delete data;reader.reset();return;}
    INITCOMMONCONTROLSEX cc{sizeof(cc),ICC_WIN95_CLASSES};InitCommonControlsEx(&cc);
    tip=CreateWindowExW(WS_EX_TOPMOST|WS_EX_NOACTIVATE,TOOLTIPS_CLASSW,nullptr,WS_POPUP|TTS_NOPREFIX|TTS_ALWAYSTIP,
        CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,bar,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(tip){auto ti=info();SendMessageW(tip,TTM_ADDTOOLW,0,LPARAM(&ti));SendMessageW(tip,TTM_SETMAXTIPWIDTH,0,px(380));}
}
void stop(){
    if(!reader)return;
    ++latest;
    hover(-1);
    if(tip){DestroyWindow(tip);tip=nullptr;}
    AcquireSRWLockExclusive(&reader->lock);reader->recipient=nullptr;ReleaseSRWLockExclusive(&reader->lock);
    SetEvent(reader->cancel);WaitForSingleObject(thread,900);CloseHandle(thread);thread=nullptr;
    reader.reset();icons.clear();decoded.clear();
}
template<class F>void check(F expect){
    Layout fit(1536,true,14),narrow(768,true,16),tiny(320,true,20),plain(1536,false,3);
    expect(!fit.more&&fit.shown==14&&fit.hit(45)==-1&&fit.hit(46)==0&&fit.hit(72)==1&&fit.hit(46+26*14)==-1,
           L"tray icons fit beside Start");
    expect(narrow.more&&narrow.shown>0&&narrow.hit(narrow.left+narrow.shown*26)==narrow.shown&&
           narrow.hit(384-126)==-1&&!tiny.more&&!tiny.shown&&plain.hit(6)==0,L"tray overflow preserves clock and logo");
    vector<Icon> sample(2);sample[0].label=L"OneDrive";sample[1].label=L"微信";
    RECT box{100,10,125,35};sample[0].rect=sample[1].rect=box;
    sample[0].key=L"one";sample[1].key=L"two";
    expect(shared(sample,sample[0])&&shared(sample,sample[1]),L"tray collapsed targets cannot receive direct clicks");
    expect(match(sample,L"微信",box,true)==1&&match(sample,L"未知",box,true)<0,L"tray shared chevron needs exact match");
    sample[1].rect={10,10,25,30};
    expect(!shared(sample,sample[0])&&!shared(sample,sample[1]),L"tray flyout has individual targets");
    sample[0].label=sample[1].label=L"同名";
    expect(match(sample,L"同名",{},false)<0,L"tray ambiguous name cannot invoke another application");
    sample[0].label=L"OneDrive";sample[1].label=L"微信";
    expect(match(sample,L"新状态",box,true)==0&&match(sample,L"微信",box,true)<0&&match(sample,L"未知",box,false)<0,
           L"tray button identity and status change");
}
}
