#pragma once

// Called only by --selftest, with private INIs and off-screen test surfaces.
void checkDockInput(const std::function<void(bool,wstring)>& expect){
    settings.erase();opt=Options{};opt.load();
    expect(opt.preset()==1&&opt.autostart&&!startupRequested(),L"first run stays in preview");
    expect(setDesktopIntent(true)&&startupRequested()&&loginCommand()==L"\""+exe+L"\" --startup",L"startup after activation");
    // A private registry hive inside checks, never the user's login entries.
    auto hive=stateDir+L"\\login-test.hiv";
    HKEY root=nullptr;
    bool loaded=RegLoadAppKeyW(hive.c_str(),&root,KEY_READ|KEY_WRITE,0,0)==ERROR_SUCCESS;
    if(loaded){
        auto readLogin=[&](){
            wchar_t value[512]{};DWORD bytes=sizeof(value);
            RegGetValueW(root,L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",L"AuroraDesktop",
                         RRF_RT_REG_SZ,nullptr,value,&bytes);
            return wstring(value);
        };
        expect(updateLoginEntry(root)&&readLogin()==loginCommand(),L"write login command to private hive");
        opt.autostart=false;
        expect(updateLoginEntry(root)&&readLogin().empty()&&updateLoginEntry(root),L"remove login command idempotently");
        opt.autostart=true;
        RegCloseKey(root);
        DeleteFileW(hive.c_str());
    }else expect(false,L"open private login test hive");
    runAction(toggleStartup);opt.load();
    expect(!startupRequested()&&opt.enabled&&!opt.autostart,L"disable startup persists");
    runAction(toggleStartup);setDesktopIntent(false);opt.load();
    expect(opt.autostart&&!opt.enabled&&!startupRequested(),L"restore suspends startup");
    for(int i=0;i<3;i++){
        runAction(presetChoice+i);opt.load();
        expect(opt.preset()==i&&opt.animation==150,L"preset "+to_wstring(i));
    }
    runAction(tune+5);opt.load();
    expect(opt.delay==500&&opt.peekDelay==650&&opt.preset()<0,L"custom timing");
    settings.erase();settings.set(L"pins",1);settings.set(L"pin0",exe);
    settings.set(L"delay",350);opt.load();
    expect(opt.pins.size()==2&&opt.indexOf({explorerPath()})==0&&opt.delay==350,L"upgrade v1.0 pins and custom delay");
    auto saved=screen;screen={-16384,-16384,-14848,-15520};
    apps=pinnedGroups();layoutDock();paintDock();placeDock(dockRect.top);
    auto point=[](int i){return POINT{dockRect.left+px(tile(i).x+slot/2),dockRect.top+px(35)};};
    apps.front().windows={center};
    POINT p=point(0);
    appearing=true;hoverDock(p);
    expect(dockHot<0&&windows.empty(),L"no preview while sliding");
    appearing=false;hoverDock({p.x,screen.bottom-1});
    expect(dockHot<0&&windows.empty(),L"bottom edge only");
    hoverDock({p.x,dockRect.bottom-4});
    expect(dockHot<0,L"lower gutter is not an icon");
    hoverDock(p);showThumbs();
    expect(dockHot==0&&windows.size()==1&&!big,L"icon shows thumbnails without Peek");
    hoverDock({p.x,dockRect.top});
    expect(windows.size()==1,L"top inset retains preview");
    SendMessageW(edge,WM_MOUSEMOVE,0,0);
    expect(dockHot<0&&windows.empty()&&!big,L"returning to edge cancels previews");
    hoverDock(p);showThumbs();
    pressDock(p);moveDockPress({p.x,dockRect.top-px(79)});
    expect(gesture.dragging&&!gesture.remove&&windows.empty()&&!big,L"drag suppresses preview and slight movement keeps pin");
    moveDockPress({p.x,dockRect.top-px(80)});
    expect(gesture.remove,L"unpin threshold");
    cancelGesture();
    expect(opt.pins.size()==2&&!gesture.busy(),L"cancel before release");
    pressDock(p);releaseDock({p.x,dockRect.top-px(81)});opt.load();
    expect(opt.indexOf({explorerPath()})<0&&opt.pins.size()==1,L"unpin Explorer persists");
    apps=pinnedGroups();apps.push_back({explorerPath(),L"Explorer",{center},false});layoutDock();
    pressDock(point(1));releaseDock({dockRect.left+px(10),point(0).y});opt.load();
    expect(opt.pins.size()==2&&opt.indexOf({explorerPath()})==0,L"promote running app at insertion gap");
    pressDock(point(0));releaseDock({point(1).x+px(8),point(1).y});opt.load();
    expect(opt.indexOf({exe})==0&&opt.indexOf({explorerPath()})==1,L"reorder pinned apps");
    pressDock(point(visibleApps));moveDockPress(point(0));
    expect(gesture.gap<0&&!gesture.remove,L"tools cannot cross separator");
    releaseDock({point(visibleApps+2).x+px(8),point(0).y});opt.load();
    expect(opt.tools==vector<int>{Trash,Start,Preferences},L"tool order retained");
    hideDock(true);opt.pins.clear();opt.saveLayout();opt.load();
    expect(opt.pins.empty(),L"persist empty dock");
    expect(dropRegistered,L"OLE edge and dock registered");

    auto linkPath=stateDir+L"\\Aurora 测试.lnk";
    wstring args=L"\"profile A\"";
    auto saveLink=[&](const wstring& path){
        Com<IShellLinkW> link;Com<IPersistFile> file;
        return SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(link.put())))&&
            SUCCEEDED(link->SetPath(path.c_str()))&&SUCCEEDED(link->SetArguments(args.c_str()))&&
            SUCCEEDED(link->SetWorkingDirectory(folder.c_str()))&&SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(file.put())))&&
            SUCCEEDED(file->Save(linkPath.c_str(),TRUE));
    };
    auto drop=[&](const wstring& path){
        Com<IShellItem> item;Com<IDataObject> data;
        if(FAILED(SHCreateItemFromParsingName(path.c_str(),nullptr,IID_PPV_ARGS(item.put())))||
           FAILED(item->BindToHandler(nullptr,BHID_DataObject,IID_PPV_ARGS(data.put()))))return false;
        Com<DockDrop> target;target.p=new DockDrop;
        DWORD allowed=DROPEFFECT_LINK|DROPEFFECT_COPY|DROPEFFECT_MOVE,effect=allowed;
        POINTL bottom{screen.left+deskW()/2,screen.bottom-1};
        target->DragEnter(data,MK_LBUTTON,bottom,&effect);
        if(effect||!gesture.external||!IsWindowVisible(dock)){target->DragLeave();endExternal();return false;}
        target->DragLeave();
        POINTL pos{dockRect.left+px(15),dockRect.top+px(30)};
        effect=allowed;target->DragEnter(data,MK_LBUTTON,pos,&effect);
        effect=allowed;target->Drop(data,0,pos,&effect);
        return effect==DROPEFFECT_LINK&&!gesture.busy()&&exists(path);
    };
    expect(drop(exe)&&opt.pins.size()==1,L"Shell data object EXE edge to dock");
    expect(saveLink(exe)&&drop(linkPath),L"Shell data object shortcut");
    opt.load();
    expect(opt.indexOf({exe,args})==0&&opt.pins.size()==2&&opt.pins.front().work==folder,L"quoted arguments and working directory");
    expect(drop(exe)&&opt.indexOf({exe})==0&&opt.pins.size()==2,L"duplicate moves without copying");
    auto shared=pinnedGroups();
    expect(attachWindow(shared,exe,center)&&shared.size()==2&&shared[0].windows==shared[1].windows&&
           shared[0].windows.size()==1,L"ambiguous window shared by profile launchers");
    Launcher rejected;
    expect(saveLink(settings.path)&&!launcherFromFile(linkPath,rejected)&&!launcherFromFile(settings.path,rejected),
           L"reject documents and document links");
    DeleteFileW(linkPath.c_str());
    hideDock(true);ShowWindow(edge,SW_HIDE);screen=saved;
}
