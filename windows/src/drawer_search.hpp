#pragma once
#include "base.hpp"

namespace drawer_search {
// Use the ICU C API bundled with Windows. Loading dynamically also allows the
// app to run with plain name search on systems without the transliterator.
class Mandarin {
    using Open=void*(__cdecl*)(const wchar_t*,int32_t,int,const wchar_t*,int32_t,void*,int32_t*);
    using Convert=void(__cdecl*)(const void*,wchar_t*,int32_t*,int32_t,int32_t,int32_t*,int32_t*);
    using Close=void(__cdecl*)(void*);
    HMODULE module=nullptr;
    void *engine=nullptr;
    Convert convert=nullptr;
    Close close=nullptr;
    std::map<wchar_t,wstring> cache;
public:
    Mandarin(){
        module=LoadLibraryW(sysPath(L"icu.dll").c_str());
        if(!module)module=LoadLibraryW(sysPath(L"icuin.dll").c_str());
        if(!module)return;
        auto open=(Open)GetProcAddress(module,"utrans_openU");
        convert=(Convert)GetProcAddress(module,"utrans_transUChars");
        close=(Close)GetProcAddress(module,"utrans_close");
        int32_t status=0;
        if(open&&convert&&close)engine=open(L"Han-Latin; Latin-ASCII",-1,0,nullptr,0,nullptr,&status);
    }
    Mandarin(const Mandarin&)=delete;
    Mandarin& operator=(const Mandarin&)=delete;
    ~Mandarin(){
        if(engine)close(engine);
        if(module)FreeLibrary(module);
    }
    const wstring& syllable(wchar_t ch){
        auto p=cache.emplace(ch,wstring(1,ch));
        if(p.second&&engine){
            wchar_t text[32]={ch};
            int32_t length=1,limit=1,status=0;
            convert(engine,text,&length,32,0,&limit,&status);
            if(status<=0&&length>0&&length<32)p.first->second=lower(wstring(text,length));
        }
        return p.first->second;
    }
};

wstring normalize(wstring name){
    name.erase(std::remove_if(name.begin(),name.end(),[](wchar_t c){
        return c==L' '||c==L'\t'||c==0x3000||c==0xa0;
    }),name.end());
    return lower(name);
}

struct Key {
    wstring literal,full,initials;
    explicit Key(const wstring& name):literal(normalize(name)){
        for(size_t i=0;i<literal.size();i++){
            wchar_t ch=literal[i];
            if(ch<0x3400||ch>0x9fff){
                full+=ch;initials+=ch;
                continue;
            }
            // ICU's single-character pronunciations miss these common names.
            static Mandarin mandarin;
            wchar_t prev=i?literal[i-1]:0,next=literal[i+1];
            wstring reading=mandarin.syllable(ch);
            if(ch==L'乐'&&prev==L'音')reading=L"yue";
            if(ch==L'行'&&prev==L'银')reading=L"hang";
            if(ch==L'地'&&next==L'图')reading=L"di";
            if(ch==L'重'&&next==L'庆')reading=L"chong";
            if(ch==L'长'&&(next==L'城'||next==L'沙'||next==L'江'||next==L'安'))reading=L"chang";
            full+=reading;initials+=reading[0];
        }
    }
    int rank(const wstring& query)const{
        if(query.empty()||literal==query)return 0;
        auto direct=literal.find(query);
        if(direct!=wstring::npos)return direct==0?1:2;
        if(full==query||initials==query)return 3;
        auto a=full.find(query),b=initials.find(query);
        if(a==0||b==0)return 4;
        return a!=wstring::npos||b!=wstring::npos?5:-1;
    }
};
}
