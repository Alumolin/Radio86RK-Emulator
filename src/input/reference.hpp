#pragma once
#include "profiles.hpp"
namespace rk::keys {
inline std::wstring hexCode(unsigned n,unsigned digits=2) {
    std::wstring s(digits,L'0');for(unsigned i=digits;i;--i){s[i-1]=L"0123456789ABCDEF"[n&15];n>>=4;}return s;
}
inline std::wstring scanName(unsigned sc) {
    for(unsigned i=0;i<26;++i) if(letterScan[i]==sc)return std::wstring(1,wchar_t(L'A'+i));
    if(sc>=2 && sc<=11)return std::wstring(1,wchar_t(L'0'+((sc-1)%10)));
    if(sc>=0x3b && sc<=0x44)return L"F"+std::to_wstring(sc-0x3a);
    static constexpr std::pair<unsigned,const wchar_t*> names[]={
        {1,L"Esc"},{12,L"-"},{13,L"="},{14,L"Backspace"},{15,L"Tab"},{26,L"["},{27,L"]"},
        {28,L"Enter"},{29,L"Left Ctrl"},{39,L";"},{40,L"'"},{41,L"\u0060"},{42,L"Left Shift"},{43,L"\\"},
        {51,L","},{52,L"."},{53,L"/"},{54,L"Right Shift"},{55,L"Num *"},{56,L"Left Alt"},
        {57,L"Space"},{58,L"Caps Lock"},{69,L"Num Lock"},{70,L"Scroll Lock"},{71,L"Num 7"},
        {72,L"Num 8"},{73,L"Num 9"},{74,L"Num -"},{75,L"Num 4"},{76,L"Num 5"},{77,L"Num 6"},
        {78,L"Num +"},{79,L"Num 1"},{80,L"Num 2"},{81,L"Num 3"},{82,L"Num 0"},{83,L"Num ."},
        {86,L"ISO 102"},{87,L"F11"},{88,L"F12"},{0x11c,L"Num Enter"},{0x11d,L"Right Ctrl"},
        {0x135,L"Num /"},{0x138,L"Right Alt"},{0x147,L"Home"},{0x148,L"Up"},{0x149,L"Page Up"},
        {0x14b,L"Left"},{0x14d,L"Right"},{0x14f,L"End"},{0x150,L"Down"},{0x151,L"Page Down"},
        {0x152,L"Insert"},{0x153,L"Delete"},{0x137,L"Print Screen"},{0x145,L"Pause"}};
    for(auto [n,s]:names) if(n==sc)return s;
    return L"SC "+hexCode(sc,3);
}
inline std::wstring chordName(Chord c) {
    std::wstring s;if(c.mods&modCtrl)s+=L"Ctrl+";if(c.mods&modAlt)s+=L"Alt+";if(c.mods&modShift)s+=L"Shift+";
    return s+scanName(c.scan);
}
inline std::wstring bindings(const Profile& p,bool rus,int id,size_t from=0,size_t limit=maxBindings) {
    std::wstring s;auto& keys=p.layers[rus][id];
    for(size_t i=from;i<keys.size() && i-from<limit;++i) {
        if(!s.empty())s+=L", ";s+=chordName(keys[i]);
    }
    return s;
}
inline std::wstring tooltip(const Profile& p,bool rus,int id,bool en=false) {
    auto all=bindings(p,rus,id);
    return name(id)+L"  ·  "+wire(id)+L"\r\n"+purpose(id,en)+L"\r\n"+
        (all.empty()?(en?L"No PC key assigned":L"Клавиша ПК не назначена"):(en?L"PC: ":L"ПК: ")+all)+L"\r\n"+effect(id,en);
}
using Entry=std::array<std::wstring,5>;
inline Entry entry(const Profile& p,bool rus,int id,bool en=false) {
    auto first=bindings(p,rus,id,0,1);
    return {name(id),purpose(id,en),first.empty()?(en?L"Unassigned":L"Клавиша ПК не назначена"):first,
        bindings(p,rus,id,1),wire(id)+L" · "+effect(id,en)};
}
inline std::wstring fold(std::wstring s) {
    for(auto& c:s){if(c>=L'A'&&c<=L'Z')c+=32;else if(c>=L'А'&&c<=L'Я')c+=32;else if(c==L'Ё')c=L'ё';}return s;
}
inline std::wstring escapeCell(std::wstring_view value) {
    std::wstring result;
    for(wchar_t ch:value) {
        if(std::wstring_view(L"\\|\x60*_[]<>").find(ch)!=std::wstring_view::npos)result+=L'\\';
        result+=ch;
    }
    return result;
}
inline std::wstring markdown(const Profile& p,bool rus,const std::vector<int>& ids,bool en=false) {
    std::wstring s=en?L"| RK key | Function | PC key | Alternatives | Notes |\n":L"| Клавиша РК | Назначение | Клавиша ПК | Альтернативы | Примечание |\n";
    s+=L"|---|---|---|---|---|\n";
    for(int id:ids) {
        s+=L"|";for(const auto& value:entry(p,rus,id,en))s+=L" "+escapeCell(value)+L" |";
        s+=L"\n";
    }return s;
}
}
