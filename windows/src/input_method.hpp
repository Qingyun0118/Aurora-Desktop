#pragma once
#include "base.hpp"
#include <imm.h>
#include <msctf.h>

namespace InputMethod {
enum class Mode { Unknown, Native, Latin };
constexpr UINT_PTR timer=14;
constexpr int hit=8;

// The typing window belongs to another thread. Consult its default IME
// window without attaching input queues or reading any text.
inline Mode modeOf(HWND focus){
    HWND ime=ImmGetDefaultIMEWnd(focus);
    if(!ime)return Mode::Unknown;
    auto query=[&](WPARAM command,DWORD_PTR& value){
        return SendMessageTimeoutW(ime,WM_IME_CONTROL,command,0,
            SMTO_ABORTIFHUNG|SMTO_BLOCK|SMTO_ERRORONEXIT,10,&value)!=0;
    };
    // IMC_GETOPENSTATUS and IMC_GETCONVERSIONMODE are missing from MinGW.
    DWORD_PTR open=0,conversion=0;
    if(!query(0x0005,open))return Mode::Unknown;
    if(!open)return Mode::Latin;
    if(!query(0x0001,conversion))return Mode::Unknown;
    return conversion&IME_CMODE_NATIVE?Mode::Native:Mode::Latin;
}

inline wstring badge(const wstring& text){
    auto name=lower(text);
    if(name.find(L"五笔")!=wstring::npos||name.find(L"wubi")!=wstring::npos)return L"五";
    if(name.find(L"微信")!=wstring::npos||name.find(L"wechat")!=wstring::npos)return L"微";
    if(name.find(L"搜狗")!=wstring::npos||name.find(L"sogou")!=wstring::npos)return L"搜";
    if(name.find(L"拼音")!=wstring::npos||name.find(L"pinyin")!=wstring::npos)return L"拼";
    if(name.find(L"注音")!=wstring::npos||name.find(L"bopomofo")!=wstring::npos)return L"注";
    if(name.find(L"倉頡")!=wstring::npos||name.find(L"cangjie")!=wstring::npos)return L"倉";
    return {};
}

inline wstring labelFor(LANGID lang,Mode mode,const wstring& method){
    switch(PRIMARYLANGID(lang)){
        case LANG_CHINESE:{
            if(mode==Mode::Unknown){
                if(!method.empty())return method;
                return SUBLANGID(lang)==SUBLANG_CHINESE_SIMPLIFIED||SUBLANGID(lang)==SUBLANG_CHINESE_SINGAPORE?L"简":L"繁";
            }
            wstring label=mode==Mode::Native?L"中":L"英";
            return method.empty()?label:label+L" "+method;
        }
        case LANG_JAPANESE:return mode==Mode::Unknown?L"JP":mode==Mode::Native?L"あ":L"A";
        case LANG_KOREAN:return mode==Mode::Unknown?L"KO":mode==Mode::Native?L"한":L"A";
        default:{
            wchar_t code[12]{};
            if(!GetLocaleInfoW(MAKELCID(lang,SORT_DEFAULT),LOCALE_SISO639LANGNAME,code,12))return L"⌨";
            CharUpperBuffW(code,lstrlenW(code));
            return code;
        }
    }
}

struct Indicator {
    Com<ITfInputProcessorProfiles> profiles;
    Com<ITfInputProcessorProfileMgr> manager;
    GUID profile{};
    wstring method,label=L"⌨";
    HKL layout=nullptr;
    HWND lastFocus=nullptr;
    ULONGLONG nextProfile=0;

    void start(){
        if(SUCCEEDED(CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,
                                      IID_PPV_ARGS(profiles.put()))))
            profiles->QueryInterface(IID_PPV_ARGS(manager.put()));
        update();
    }
    void stop(){manager.reset();profiles.reset();}
    void readProfile(LANGID lang){
        TF_INPUTPROCESSORPROFILE active{};
        if(!manager||manager->GetActiveProfile(GUID_TFCAT_TIP_KEYBOARD,&active)!=S_OK||
           active.langid!=lang||active.dwProfileType!=TF_PROFILETYPE_INPUTPROCESSOR){
            profile={};method.clear();return;
        }
        if(IsEqualGUID(profile,active.guidProfile))return;
        profile=active.guidProfile;
        BSTR description=nullptr;
        profiles->GetLanguageProfileDescription(active.clsid,lang,profile,&description);
        method=description?badge(description):L"";
        SysFreeString(description);
    }
    bool update(){
        HWND foreground=GetForegroundWindow();
        if(!foreground)return false;
        DWORD thread=GetWindowThreadProcessId(foreground,nullptr);
        GUITHREADINFO info{sizeof(info)};
        HWND focus=thread&&GetGUIThreadInfo(thread,&info)&&info.hwndFocus?info.hwndFocus:foreground;
        HKL hkl=GetKeyboardLayout(GetWindowThreadProcessId(focus,nullptr));
        if(!hkl)return false;
        LANGID lang=LOWORD(uintptr_t(hkl));
        auto primary=PRIMARYLANGID(lang);
        if(primary!=LANG_CHINESE&&primary!=LANG_JAPANESE&&primary!=LANG_KOREAN&&layout==hkl)return false;
        ULONGLONG now=GetTickCount64();
        if(primary==LANG_CHINESE&&(hkl!=layout||focus!=lastFocus||now>=nextProfile)){
            readProfile(lang);
            nextProfile=now+1000;
        }
        lastFocus=focus;layout=hkl;
        Mode mode=(primary==LANG_CHINESE||primary==LANG_JAPANESE||primary==LANG_KOREAN)
            ?modeOf(focus):Mode::Unknown;
        auto next=labelFor(lang,mode,method);
        if(next==label)return false;
        label=move(next);
        return true;
    }
};
inline Indicator current;

template<class F>void check(F expect){
    auto pinyin=badge(L"Microsoft Pinyin");
    expect(labelFor(0x0804,Mode::Native,pinyin)==L"中 拼"&&labelFor(0x0804,Mode::Latin,pinyin)==L"英 拼"&&
           labelFor(0x0804,Mode::Unknown,pinyin)==L"拼",L"IME Pinyin mode and unavailable state");
    expect(labelFor(0x0409,Mode::Unknown,pinyin)==L"EN"&&badge(L"微软五笔")==L"五"&&
           labelFor(0x0404,Mode::Unknown,L"")==L"繁",L"IME layout fallback and profile changes");
}
}
