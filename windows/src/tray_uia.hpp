#pragma once
// The reader creates this client only for a user gesture. Prefer the
// Explorer button's own accessibility actions to app-specific messages.
#include <uiautomationclient.h>
namespace TrayIcons {
namespace UIA {
#if !defined(__IUIAutomation_INTERFACE_DEFINED__)
// The MinGW 8.1 SDK ships the UIA property IDs but not the client interfaces.
// Use the layout from UIAutomationCore's published type library. This is a
// subset of the fixed COM ABI, with unused slots named by zero-based index.
#define AURORA_UA_SKIP(n) virtual HRESULT STDMETHODCALLTYPE unused##n()=0;
#define AURORA_UA_TEN(n) AURORA_UA_SKIP(n##0) AURORA_UA_SKIP(n##1) AURORA_UA_SKIP(n##2) AURORA_UA_SKIP(n##3) AURORA_UA_SKIP(n##4) AURORA_UA_SKIP(n##5) AURORA_UA_SKIP(n##6) AURORA_UA_SKIP(n##7) AURORA_UA_SKIP(n##8) AURORA_UA_SKIP(n##9)
using IUIAutomationCondition=IUnknown;
struct IUIAutomationElement;
struct IUIAutomationElementArray: IUnknown {
    virtual HRESULT STDMETHODCALLTYPE get_Length(int*)=0;
    virtual HRESULT STDMETHODCALLTYPE GetElement(int,IUIAutomationElement**)=0;
};
struct IUIAutomation: IUnknown {
    AURORA_UA_SKIP(3) AURORA_UA_SKIP(4) AURORA_UA_SKIP(5)
    virtual HRESULT STDMETHODCALLTYPE ElementFromHandle(HWND,IUIAutomationElement**)=0;
    AURORA_UA_SKIP(7) AURORA_UA_SKIP(8) AURORA_UA_SKIP(9) AURORA_UA_TEN(1)
    AURORA_UA_SKIP(20) AURORA_UA_SKIP(21) AURORA_UA_SKIP(22)
    virtual HRESULT STDMETHODCALLTYPE CreatePropertyCondition(int,VARIANT,IUIAutomationCondition**)=0;
    AURORA_UA_SKIP(24) AURORA_UA_SKIP(25) AURORA_UA_SKIP(26) AURORA_UA_SKIP(27)
    virtual HRESULT STDMETHODCALLTYPE CreateOrCondition(IUIAutomationCondition*,IUIAutomationCondition*,IUIAutomationCondition**)=0;
};
struct IUIAutomationElement: IUnknown {
    AURORA_UA_SKIP(3) AURORA_UA_SKIP(4) AURORA_UA_SKIP(5)
    virtual HRESULT STDMETHODCALLTYPE FindAll(int,IUIAutomationCondition*,IUIAutomationElementArray**)=0;
    AURORA_UA_SKIP(7) AURORA_UA_SKIP(8) AURORA_UA_SKIP(9)
    virtual HRESULT STDMETHODCALLTYPE GetCurrentPropertyValue(int,VARIANT*)=0;
    AURORA_UA_SKIP(11) AURORA_UA_SKIP(12) AURORA_UA_SKIP(13)
    virtual HRESULT STDMETHODCALLTYPE GetCurrentPatternAs(int,REFIID,void**)=0;
};
struct IUIAutomationElement3: IUIAutomationElement {
    AURORA_UA_SKIP(15) AURORA_UA_SKIP(16) AURORA_UA_SKIP(17) AURORA_UA_SKIP(18) AURORA_UA_SKIP(19)
    AURORA_UA_TEN(2) AURORA_UA_TEN(3) AURORA_UA_TEN(4) AURORA_UA_TEN(5)
    AURORA_UA_TEN(6) AURORA_UA_TEN(7) AURORA_UA_TEN(8) AURORA_UA_SKIP(90)
    virtual HRESULT STDMETHODCALLTYPE ShowContextMenu()=0;
};
struct IUIAutomationInvokePattern: IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Invoke()=0;
};
struct IUIAutomationLegacyIAccessiblePattern: IUnknown {
    AURORA_UA_SKIP(3)
    virtual HRESULT STDMETHODCALLTYPE DoDefaultAction()=0;
};
#undef AURORA_UA_SKIP
#undef AURORA_UA_TEN
constexpr int descendants=4,invokePattern=10000;
#else
using ::IUIAutomationElement;
constexpr auto descendants=TreeScope_Descendants;
constexpr int invokePattern=UIA_InvokePatternId;
#endif

struct Client {
    Com<IUIAutomation> api;
    Com<IUIAutomationCondition> filter;
    static bool findBy(IUIAutomation* api,int property,const wchar_t* match,IUIAutomationCondition** condition){
        VARIANT v{};v.vt=VT_BSTR;v.bstrVal=SysAllocString(match);
        HRESULT hr=api->CreatePropertyCondition(property,v,condition);
        VariantClear(&v);return SUCCEEDED(hr);
    }
    bool init(){
        constexpr GUID cls={0xe22ad333,0xb25f,0x460c,{0x83,0xd0,0x05,0x81,0x10,0x73,0x95,0xc9}};
        constexpr GUID iid={0x30cbe57d,0xd9d0,0x452a,{0xab,0x13,0x7a,0xc5,0xac,0x48,0x25,0xee}};
        if(FAILED(CoCreateInstance(cls,nullptr,CLSCTX_INPROC_SERVER,iid,(void**)api.put())))return false;
        Com<IUIAutomationCondition> view,item,icon,either;
        return findBy(api,UIA_ClassNamePropertyId,L"SystemTray.NotifyIconView",view.put())&&
            findBy(api,UIA_AutomationIdPropertyId,L"NotifyItemIcon",item.put())&&
            findBy(api,UIA_AutomationIdPropertyId,L"SystemTrayIcon",icon.put())&&
            SUCCEEDED(api->CreateOrCondition(view,item,either.put()))&&
            SUCCEEDED(api->CreateOrCondition(either,icon,filter.put()));
    }
    static wstring property(IUIAutomationElement* elem,int id){
        VARIANT v{};wstring out;
        if(SUCCEEDED(elem->GetCurrentPropertyValue(id,&v))&&v.vt==VT_BSTR&&v.bstrVal)out=v.bstrVal;
        VariantClear(&v);return out;
    }
    static RECT box(IUIAutomationElement* elem){
        VARIANT v{};RECT rect{};
        if(SUCCEEDED(elem->GetCurrentPropertyValue(UIA_BoundingRectanglePropertyId,&v))&&
           v.vt==(VT_ARRAY|VT_R8)&&v.parray&&SafeArrayGetDim(v.parray)==1&&v.parray->rgsabound[0].cElements==4){
            double *r=nullptr;
            if(SUCCEEDED(SafeArrayAccessData(v.parray,(void**)&r))){
                rect={LONG(r[0]),LONG(r[1]),LONG(r[0]+r[2]),LONG(r[1]+r[3])};
                SafeArrayUnaccessData(v.parray);
            }
        }
        VariantClear(&v);return rect;
    }
    static bool invoke(IUIAutomationElement* elem,bool right){
        if(right){
            constexpr GUID more={0x8471df34,0xaee0,0x4a01,{0xa7,0xde,0x7d,0xb9,0xaf,0x12,0xc2,0x96}};
            Com<IUIAutomationElement3> menu;
            return SUCCEEDED(elem->QueryInterface(more,(void**)menu.put()))&&menu->ShowContextMenu()==S_OK;
        }
        constexpr GUID iid={0xfb377fbe,0x8ea6,0x46d5,{0x9c,0x73,0x64,0x99,0x64,0x2d,0x30,0x59}};
        Com<IUIAutomationInvokePattern> pattern;
        if(SUCCEEDED(elem->GetCurrentPatternAs(invokePattern,iid,(void**)pattern.put()))&&pattern)
            return pattern->Invoke()==S_OK;
        constexpr GUID legacy={0x828055ad,0x355b,0x4435,{0x86,0xd5,0x3b,0x51,0xc1,0x4a,0x9b,0x1b}};
        Com<IUIAutomationLegacyIAccessiblePattern> accessible;
        return SUCCEEDED(elem->GetCurrentPatternAs(10018,legacy,(void**)accessible.put()))&&
               accessible&&accessible->DoDefaultAction()==S_OK;
    }
    static HWND overflow(){
        HWND w=FindWindowW(L"TopLevelWindowForOverflowXamlIsland",nullptr);
        return w?w:FindWindowW(L"NotifyIconOverflowWindow",nullptr);
    }
    template<class F>void buttons(HWND owner,IUIAutomationCondition* which,F handle){
        if(!owner||!which||processOf(owner)!=processOf(GetShellWindow()))return;
        Com<IUIAutomationElement> root;
        Com<IUIAutomationElementArray> entries;
        int n=0;
        if(FAILED(api->ElementFromHandle(owner,root.put()))||!root||
           FAILED(root->FindAll(descendants,which,entries.put()))||!entries||
           FAILED(entries->get_Length(&n))||n>256)return;
        for(int i=0;i<n;++i){
            Com<IUIAutomationElement> item;
            if(SUCCEEDED(entries->GetElement(i,item.put()))&&item)handle(item.p);
        }
    }
    // Called only for a direct user action when a collapsed icon has no
    // automation element yet. Leave the real flyout open on incompatibility.
    template<class F> bool expand(F allowed){
        if(!api||IsWindowVisible(overflow()))return false;
        Com<IUIAutomationCondition> chevron;
        if(!findBy(api,UIA_ClassNamePropertyId,L"SystemTray.ChevronIconView",chevron.put()))return false;
        bool expanded=false;
        buttons(tray(),chevron,[&](IUIAutomationElement* e){
            if(!expanded&&allowed()&&!IsWindowVisible(overflow()))expanded=invoke(e,false);
        });
        return expanded;
    }
};
}
}
