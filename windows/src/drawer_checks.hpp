#pragma once
// Uses a hidden native EDIT and synthetic desktop items. Never invokes Shell
// launch or creates a file on the user's desktop.
template<class F> void checkDrawer(F expect){
    using drawer_search::Key;
    expect(Key(L"腾讯会议").rank(L"txhy")>=0&&Key(L"微信").rank(L"weixin")>=0&&Key(L"微信").rank(L"wx")>=0,
           L"drawer offline pinyin and initials");
    expect(Key(L"QQ音乐").rank(L"qqyy")>=0&&Key(L"高德地图").rank(L"gaodeditu")>=0&&
           Key(L"Visual Studio Code").rank(L"visualstudiocode")==0,L"drawer mixed Chinese, spaces and polyphones");
    auto saved=move(organizer);auto dark=opt.dark;
    organizer=Organizer{};
    organizer.enabled=true;organizer.hidden=true;
    organizer.zones.push_back({1,L"开发工具"});
    organizer.zones.push_back({2,L"日常应用"});
    organizer.items={{L"a",L"微信",L"",2},{L"b",L"VS Code",L"",1},{L"c",L"腾讯会议",L"",2},
        {L"d",L"论文资料",L"",0,true},{L"e",L"实验记录.txt",L"",0},{L"f",L"日程",L"",0},
        {L"g",L"终端",L"",1},{L"h",L"音乐",L"",2},{L"i",L"计算器",L"",0}};
    bool ok=drawer_ui::create();
    expect(ok,L"drawer search edit creation");
    if(ok){
        auto& d=drawer_ui::ui;
        for(bool night:{false,true}){
            opt.dark=night;
            Canvas c(d.pixels(d.width),d.pixels(d.height),d.scale);
            d.paint(c,true);
            expect(c.png(stateDir+(night?L"\\drawer-dark.png":L"\\drawer.png"))&&
                   d.hit(d.pixels(80),d.pixels(d.gridY+48)).part==drawer_ui::Cell,L"drawer icon hit testing and render");
        }
        SetWindowTextW(d.input,L" VS CODE ");
        expect(d.results==vector<int>{1},L"drawer case and whitespace normalization");
        d.editing=true;
        SetWindowTextW(d.input,L"wx");
        SendMessageW(d.input,WM_IME_STARTCOMPOSITION,0,0);
        expect(!drawer_ui::key(VK_RETURN)&&d.selected.empty(),L"IME confirmation cannot launch an app");
        SendMessageW(d.input,WM_IME_ENDCOMPOSITION,0,0);
        SendMessageW(d.input,WM_KEYDOWN,VK_RETURN,0);
        SetWindowTextW(d.input,L"txhy");
        SendMessageW(d.input,WM_KEYDOWN,VK_RETURN,0);
        expect(d.selected==std::set<wstring>{L"a",L"c"}&&organizer.hidden,L"drawer selection survives search");
        drawer_ui::tab(1);
        expect(d.results.empty(),L"drawer filters by zone and query");
        SetWindowTextW(d.input,L"");
        expect(d.results==vector<int>{1,6},L"drawer zone filters survive clearing search");
        organizer.items.erase(organizer.items.begin());++organizer.revision;
        SetWindowTextW(d.input,L"终端");
        expect(d.results==vector<int>{5},L"drawer reindexes before a pending edit notification");
        expect(d.selected==std::set<wstring>{L"c"},L"drawer removes stale selected IDs");
        for(int i=3;i<20;i++)organizer.zones.push_back({i,L"分区名称较长的场景 "+to_wstring(i)});
        ++organizer.revision;
        d.rebuild();drawer_ui::tab(19);
        Canvas tabs(d.pixels(d.width),d.pixels(d.height),d.scale);
        d.paint(tabs,true);
        bool overflow=false,chosen=false;
        for(auto& h:d.hits){
            overflow|=h.target.part==drawer_ui::Tabs;
            chosen|=h.target==drawer_ui::Target{drawer_ui::Tab,19};
        }
        expect(overflow&&chosen&&tabs.end(),L"drawer exposes selected overflow tab");
        organizer.enabled=false;
        organizer.items.push_back({L"literal",L"TXHY.txt",L"",0});
        for(int i=0;i<250;i++)organizer.items.push_back({to_wstring(i),L"资料"+to_wstring(i)});
        ++organizer.revision;d.rebuild();
        SetWindowTextW(d.input,L"txhy");
        expect(!d.editing&&d.zone==-1&&d.results==vector<int>{8,1},L"drawer disabled groups and literal matches first");
        SetWindowTextW(d.input,L"");
        for(float scale:{1.f,1.25f,1.5f,2.f}){
            d.layout(1366,768,scale);d.select(int(d.results.size())-1);
            expect(d.pixels(d.width)<1366&&d.pixels(d.height)<768&&d.scroll==d.maxScroll()&&
                   d.first()+d.rows*d.cols>int(d.results.size())-1,L"drawer last item reachable at "+to_wstring(int(scale*100))+L"%");
        }
        bool hidden=!IsWindowVisible(drawerWindow)&&GetForegroundWindow()!=drawerWindow;
        closeDrawer();
        expect(!drawerWindow&&hidden,L"drawer hidden checks preserve foreground");
    }
    organizer=move(saved);opt.dark=dark;
}
