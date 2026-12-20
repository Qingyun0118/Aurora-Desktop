#pragma once
#include "desktop.hpp"

void clickDock(int idx,bool right);

int dockPoint(POINT p){
    if(appearing||hiding||!PtInRect(&dockRect,p))return -1;
    return dockHit(p.x-dockRect.left,p.y-dockRect.top);
}
void hoverDock(POINT p){
    if(gesture.busy()||inMenu||appearing||hiding||!IsWindowVisible(dock))return;
    int i=dockPoint(p);
    // The lower gutter and running indicators are not icon hover targets.
    if(i>=0&&i<visibleApps&&(p.y<dockRect.top+px(6)||p.y>=dockRect.top+px(59)))i=-1;
    // Keep the popup reachable across the top inset and the gap above the tile.
    if(i<0&&p.y<dockRect.top+px(6)&&IsWindowVisible(popup))return;
    if(i==dockHot)return;
    dockHot=i;
    closeThumbs();paintDock();
    if(i>=0&&i<visibleApps&&opt.previews&&!apps[groupStart+i].windows.empty())
        SetTimer(host,previewTimer,max(1,opt.delay),nullptr);
}
void previewIfHovered(){
    KillTimer(host,previewTimer);
    POINT p{};GetCursorPos(&p);
    if(dockHot>=0&&dockPoint(p)==dockHot&&WindowFromPoint(p)==dock&&!inMenu)showThumbs();
}
void peekIfHovered(){
    KillTimer(host,peekTimer);
    POINT p{};GetCursorPos(&p);
    if(WindowFromPoint(p)!=popup||inMenu||thumbHot<0||thumbHot>=int(windows.size()))return;
    ScreenToClient(popup,&p);
    if(PtInRect(&windows[thumbHot].box,p))startPeek();
}
void cancelGesture(){
    bool external=gesture.external;
    gesture={};offsets.clear();
    for(auto timer:{dragTimer,dropLeaveTimer,gapTimer})KillTimer(host,timer);
    if(dock&&GetCapture()==dock)ReleaseCapture();
    if(external&&!stopping)configureEdge();
}
void animateGap(){
    if(offsets.size()!=size_t(visibleApps+3))offsets.assign(visibleApps+3,0);
    bool changing=false;
    for(int i=0;i<visibleApps+3;i++){
        float target=0;
        if(gesture.gap>=0&&gesture.tool==(i>=visibleApps)){
            int pos=gesture.tool?i-visibleApps:i+groupStart;
            if(pos==gesture.gap-1)target=-5;
            if(pos==gesture.gap)target=5;
        }
        auto &v=offsets[i];
        if(std::abs(v-target)<.4f)v=target;
        else {v+=(target-v)*.42f;changing=true;}
    }
    if(!changing)KillTimer(host,gapTimer);
    if(IsWindowVisible(dock))paintDock();
}
void updateGap(int gap,bool remove=false){
    if(gesture.gap==gap&&gesture.remove==remove)return;
    gesture.gap=gap;gesture.remove=remove;
    SetTimer(host,gapTimer,16,nullptr);
    animateGap();
}
bool isFixed(int index){
    return index>=0&&index<int(apps.size())&&apps[index].fixed;
}
void positionDrag(POINT p){
    float x=(p.x-dockRect.left)/dpi;
    if(!gesture.external&&!gesture.tool&&isFixed(gesture.source)&&p.y<=dockRect.top-px(80)){
        updateGap(-1,true);return;
    }
    if(!PtInRect(&dockRect,p)){updateGap(-1);return;}
    const float boundary=tile(visibleApps).x-5;
    if(gesture.tool){
        updateGap(x>=boundary?clamp(int((x-tile(visibleApps).x)/slot+.5f),0,3):-1);
        return;
    }
    if(x>boundary){updateGap(-1);return;}
    const int pins=int(opt.pins.size());
    int at=groupStart+clamp(int((x-9)/slot+.5f),0,visibleApps);
    if(gesture.external||isFixed(gesture.source)){
        // Leave the temporary running section separate from the saved list.
        if(groupStart>pins){updateGap(-1);return;}
        at=min(at,pins);
    }else if(at<=pins&&!apps[gesture.source].pinnable()){updateGap(-1);return;}
    updateGap(at);
}
void reloadDock(){
    closeThumbs();dockHot=-1;
    apps=groups();layoutDock();configureEdge();
    if(IsWindowVisible(dock)){placeDock(dockRect.top);paintDock();}
    checkLeave();
}
bool tryPin(const Launcher& launcher,int gap){
    if(!opt.pin(launcher,gap)){
        notice=L"固定应用已达上限，请先取消固定";paintCenter();return false;
    }
    opt.saveLayout();return true;
}
void unpin(const Launcher& launcher){
    int i=opt.indexOf(launcher);
    if(i>=0){opt.pins.erase(opt.pins.begin()+i);opt.saveLayout();}
}
template<typename T> void reorder(vector<T>& list,int from,int gap){
    if(from<0||from>=int(list.size())||gap<0||gap>int(list.size()))return;
    T item=move(list[from]);list.erase(list.begin()+from);
    list.insert(list.begin()+gap-(from<gap?1:0),move(item));
}
void commitDrag(const DockGesture& g){
    if(g.remove){
        if(!g.tool&&isFixed(g.source))unpin(apps[g.source].launcher());
    }else if(g.gap>=0){
        if(g.tool){
            reorder(opt.tools,g.source,g.gap);
            opt.saveLayout();
        }else if(g.gap<=int(opt.pins.size())){
            tryPin(apps[g.source].launcher(),g.gap);
        }else{
            temporaryOrder.clear();
            for(auto& a:apps)if(!a.fixed)temporaryOrder.push_back(a.path);
            int first=int(opt.pins.size());
            reorder(temporaryOrder,g.source-first,g.gap-first);
        }
    }
}
void pressDock(POINT p){
    if(gesture.busy())return;
    if(appearing&&p.y<dockRect.bottom&&dockHit(p.x-dockRect.left,p.y-dockY)>=0){
        KillTimer(host,animateTimer);appearing=false;placeDock(dockRect.top);
    }
    int i=dockPoint(p);
    if(i<0)return;
    closeThumbs();KillTimer(host,hideTimer);
    dockHot=-1;paintDock();
    gesture.down=i;gesture.origin=p;
    gesture.tool=i>=visibleApps;
    gesture.source=gesture.tool?i-visibleApps:groupStart+i;
    SetCapture(dock);
    // A non-activating window may receive captured moves only inside its bounds.
    SetTimer(host,dragTimer,16,nullptr);
}
void moveDockPress(POINT p){
    if(gesture.down<0)return;
    if(!gesture.dragging){
        if(std::abs(p.x-gesture.origin.x)<px(5)&&std::abs(p.y-gesture.origin.y)<px(5))return;
        gesture.dragging=true;dockHot=-1;paintDock();
    }
    positionDrag(p);
}
void releaseDock(POINT p){
    if(gesture.down<0)return;
    moveDockPress(p);
    auto g=gesture;cancelGesture();
    if(g.dragging){
        commitDrag(g);reloadDock();
    }else if(dockPoint(p)==g.down){
        clickDock(g.down,false);checkLeave();
    }else checkLeave();
}
void dragTick(){
    if(!gesture.busy())return;
    POINT p{};GetCursorPos(&p);
    if(gesture.down>=0){
        if(GetAsyncKeyState(VK_ESCAPE)&0x8000){cancelGesture();reloadDock();return;}
        if(!(GetAsyncKeyState(VK_LBUTTON)&0x8000)){releaseDock(p);return;}
        moveDockPress(p);
    }
    if(gesture.tool||(!gesture.external&&!gesture.dragging)||!PtInRect(&dockRect,p))return;
    // Page the app strip while holding a drag at either end.
    static ULONGLONG nextPageAt=0;
    auto now=GetTickCount64();
    if(now<nextPageAt)return;
    float x=(p.x-dockRect.left)/dpi;
    float end=tile(visibleApps).x-5;
    int delta=x<14?-1:(x>end-14&&x<end?1:0);
    int last=int(apps.size())-visibleApps;
    if(gesture.external||isFixed(gesture.source))last=min(last,int(opt.pins.size()));
    int next=clamp(groupStart+delta,0,last);
    if(next==groupStart)return;
    groupStart=next;nextPageAt=now+320;positionDrag(p);paintDock();
}
void endExternal(){
    if(!gesture.external)return;
    cancelGesture();dockHot=-1;
    if(IsWindowVisible(dock))paintDock();
    checkLeave();
}
bool dropFile(IDataObject* obj,Launcher& item){
    FORMATETC format{CF_HDROP,nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};
    STGMEDIUM medium{};
    if(FAILED(obj->GetData(&format,&medium)))return false;
    HDROP drop=reinterpret_cast<HDROP>(medium.hGlobal);
    wchar_t path[4096]{};
    bool one=DragQueryFileW(drop,0xffffffff,nullptr,0)==1&&
             DragQueryFileW(drop,0,nullptr,0)<4096&&DragQueryFileW(drop,0,path,4096)>0;
    ReleaseStgMedium(&medium);
    return one&&launcherFromFile(path,item);
}
// The edge receives OLE drag events even when Explorer owns the mouse capture.
// The dock and its bottom gap use the same target so the drop survives the crossing.
class DockDrop final : public IDropTarget {
    LONG refs=1;
    Launcher item;
    bool valid=false;
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** out)override{
        if(!out)return E_POINTER;
        *out=nullptr;
        if(iid!=IID_IUnknown&&iid!=IID_IDropTarget)return E_NOINTERFACE;
        *out=static_cast<IDropTarget*>(this);AddRef();return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef()override{return InterlockedIncrement(&refs);}
    ULONG STDMETHODCALLTYPE Release()override{
        LONG left=InterlockedDecrement(&refs);if(!left)delete this;return left;
    }
    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* obj,DWORD keys,POINTL p,DWORD* effect)override{
        valid=!blocked&&!locked&&!revealed&&gesture.down<0&&dropFile(obj,item);
        if(valid){
            KillTimer(host,dropLeaveTimer);KillTimer(host,hideTimer);
            gesture.external=true;
            closeThumbs();showDock();dockHot=-1;
            KillTimer(host,animateTimer);appearing=hiding=false;
            if(groupStart>int(opt.pins.size()))groupStart=0;
            configureEdge();placeDock(dockRect.top);paintDock();
            SetTimer(host,dragTimer,32,nullptr);
        }
        return DragOver(keys,p,effect);
    }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD,POINTL p,DWORD* effect)override{
        DWORD allowed=*effect;*effect=DROPEFFECT_NONE;
        if(!valid||!gesture.external||blocked||locked)return S_OK;
        positionDrag({p.x,p.y});
        if(gesture.gap>=0&&(opt.pins.size()<maxPins||opt.indexOf(item)>=0))
            *effect=(allowed&DROPEFFECT_LINK)?DROPEFFECT_LINK:allowed&DROPEFFECT_COPY;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragLeave()override{
        valid=false;
        if(gesture.external)SetTimer(host,dropLeaveTimer,180,nullptr);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* obj,DWORD keys,POINTL p,DWORD* effect)override{
        DragOver(keys,p,effect);
        Launcher finalItem;
        if(!*effect||!dropFile(obj,finalItem)||!item.same(finalItem)||!tryPin(finalItem,gesture.gap))*effect=DROPEFFECT_NONE;
        valid=false;endExternal();
        if(*effect)reloadDock();
        return S_OK;
    }
};
bool dropRegistered=false;
void registerDrops(){
    auto target=new DockDrop;
    if(SUCCEEDED(RegisterDragDrop(edge,target))){
        dropRegistered=SUCCEEDED(RegisterDragDrop(dock,target));
        if(!dropRegistered)RevokeDragDrop(edge);
    }
    target->Release();
    if(!dropRegistered)notice=L"无法启用拖放，可在 Dock 设置中添加应用";
}
void revokeDrops(){
    if(dropRegistered){RevokeDragDrop(edge);RevokeDragDrop(dock);dropRegistered=false;}
}
