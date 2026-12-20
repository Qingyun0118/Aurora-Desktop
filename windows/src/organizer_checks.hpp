#pragma once
template<class F> void checkOrganizer(F expect){
    using namespace DesktopControl;
    auto original=move(organizer);
    organizer=Organizer{};
    auto& model=organizer;
    expect(!model.enabled&&!model.hidden&&model.zones.size()==1&&model.zones[0].id==0,L"desktop default opt-in");
    model.items={{L"app-a",L"微信",L"test-a.lnk"},{L"app-b",L"微信",L"test-b.lnk"},
                 {L"folder",L"论文资料",L"folder",0,true}};
    auto id=model.create(L"  日常应用  ");
    expect(id>0&&model.zones.back().name==L"日常应用"&&model.create(L"日常应用")<0&&model.create(L" \t ")<0&&
           !model.dissolve(0)&&!model.rename(0,L"其他"),L"reserved inbox and duplicate names");
    expect(model.setState(true,false)&&model.assign({L"app-a",L"folder"},id)&&model.items[0].zone==id&&
           model.items[1].zone==0&&model.items[2].zone==id&&model.items[0].path==L"test-a.lnk",
           L"virtual zones preserve paths and duplicate display names");
    expect(!model.assign({L"app-a",L"missing"},0)&&model.items[0].zone==id&&model.rename(id,L"常用 & 收藏"),
           L"atomic multi selection and zone rename");
    RECT area{41,52,362,410};
    expect(model.place(id,area)&&model.setState(true,true)&&model.setState(false,true),L"hide and disable separately");
    Organizer restored;
    expect(restored.read()&&!restored.enabled&&restored.hidden&&restored.findZone(id)&&
           restored.findZone(id)->name==L"常用 & 收藏"&&EqualRect(&area,&restored.findZone(id)->bounds)&&
           restored.membership[L"app-a"]==id,L"desktop layout and visibility roundtrip");
    expect(model.moved(L"app-a",L"renamed")&&model.membership.count(L"renamed")&&!model.membership.count(L"app-a"),
           L"desktop rename preserves assignment");
    expect(model.dissolve(id)&&model.membership.empty()&&model.items[2].zone==0&&model.items.size()==3,
           L"dissolve returns all items to inbox");
    expect(needIconsHidden(true,false)&&needIconsHidden(false,true)&&needIconsHidden(true,true)&&
           !needIconsHidden(false,false),L"single visible desktop layer");
    Clicks pair;
    POINT a{10,10},b{450,390};
    pair.begin(a,true);bool accepted=!pair.release(a,100,true);
    pair.begin(a,true);accepted=accepted&&pair.release(a,110,true);
    pair.begin(a,true);pair.motion(b);pair.motion(a);pair.release(a,210,true);
    pair.begin(a,true);accepted=accepted&&!pair.release(a,240,true);
    pair.begin(a,false);pair.begin(a,true);accepted=accepted&&!pair.release(a,250,true);
    pair.begin(b,true);accepted=accepted&&!pair.release(b,260,true);
    pair.begin(b,true);accepted=accepted&&!pair.release(b,270+GetDoubleClickTime(),true);
    expect(accepted,L"only two blank clicks toggle the desktop");
    expect(!DesktopView::apply(true),L"isolated tests cannot change native desktop");
    // Use our own off-screen Z-order anchor. Never restack against the
    // actual desktop or change Explorer's icon display during a check.
    RECT oldScreen=screen,oldBar=barRect;
    float oldDpi=dpi;
    screen={-30000,-30000,-27952,-28848};barRect={-30000,-30000,-27952,-29965};dpi=1.25f;
    HWND layer=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,L"STATIC",L"",WS_POPUP,
        screen.left,screen.top,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    model=Organizer{};
    model.loaded=true;
    model.items={{L"a",L"A"},{L"b",L"B"},{L"c",L"C"}};
    int other=model.create(L"工具");
    bool arranged=layer&&other>0&&model.assign({L"a",L"b"},other)&&model.setState(true,false);
    auto restoredPanels=[&](bool grouped){
        if(!ZoneUI::apply(layer))return false;
        auto inbox=ZoneUI::find(0),tools=ZoneUI::find(other);
        if(!inbox||inbox->items.size()!=(grouped?1u:3u)||!IsWindowVisible(inbox->window))return false;
        if(grouped?(!tools||tools->items.size()!=2||!IsWindowVisible(tools->window)):tools!=nullptr)return false;
        // Force the hidden inbox to be immediately above the desktop.
        ShowWindow(inbox->window,SW_HIDE);
        if(!SetWindowPos(layer,inbox->window,0,0,0,0,SWP_NOSIZE|SWP_NOMOVE|SWP_NOACTIVATE))return false;
        if(!ZoneUI::apply(layer)||!IsWindowVisible(inbox->window))return false;
        HWND prev=GetWindow(layer,GW_HWNDPREV);
        if(grouped&&prev==tools->window)prev=GetWindow(prev,GW_HWNDPREV);
        return prev==inbox->window;
    };
    auto cycle=[&](bool grouped){
        for(int i=0;i<8;++i){
            if(!model.setState(true,true))return false;
            closeZones();
            if(!ZoneUI::panels.empty()||!model.setState(true,false)||!restoredPanels(grouped))return false;
        }
        return true;
    };
    expect(arranged&&restoredPanels(true)&&cycle(true),L"inbox and populated group return together after hide");
    expect(model.dissolve(other)&&restoredPanels(false)&&cycle(false),L"inbox remains visible after last group dissolves");
    closeZones();
    if(layer)DestroyWindow(layer);
    screen=oldScreen;barRect=oldBar;dpi=oldDpi;
    DeleteFileW(organizerPath().c_str());
    organizer=move(original);
}
