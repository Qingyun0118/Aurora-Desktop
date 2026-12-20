#pragma once
#include "base.hpp"

// Keep the user's preference separate from explicit desktop activation.
// A stale Run entry must not reactivate a restored or preview-only desktop.
bool startupRequested(){return opt.autostart&&opt.enabled;}
wstring loginCommand(){return L"\""+exe+L"\" --startup";}
bool updateLoginEntry(HKEY root){
    constexpr auto key=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
    constexpr auto name=L"AuroraDesktop";
    if(!startupRequested()){
        LSTATUS status=RegDeleteKeyValueW(root,key,name);
        return status==ERROR_SUCCESS||status==ERROR_FILE_NOT_FOUND||status==ERROR_PATH_NOT_FOUND;
    }
    auto command=loginCommand();
    HKEY handle=nullptr;
    if(command.size()>=260||RegCreateKeyExW(root,key,0,nullptr,0,KEY_SET_VALUE,nullptr,&handle,nullptr)!=ERROR_SUCCESS)
        return false;
    auto status=RegSetValueExW(handle,name,0,REG_SZ,reinterpret_cast<const BYTE*>(command.c_str()),
                              DWORD((command.size()+1)*sizeof(wchar_t)));
    RegCloseKey(handle);
    return status==ERROR_SUCCESS;
}
bool syncStartup(){
    return testing||updateLoginEntry(HKEY_CURRENT_USER);
}
bool setDesktopIntent(bool enable){
    opt.enabled=enable;
    bool saved=settings.set(L"desktopEnabled",enable);
    return syncStartup()&&saved;
}
