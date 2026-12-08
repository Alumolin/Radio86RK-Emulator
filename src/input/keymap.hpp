#pragma once
#include "devices/keyboard.hpp"
#include <algorithm>
#include <array>
#include <compare>
#include <optional>
#include <string>
#include <vector>

namespace rk::keys {
constexpr int shift=64, control=65, alphabet=66, reset=67, count=68;
enum class Mode { Original, Modern, Phonetic, Custom };
constexpr int modShift=1, modCtrl=2, modAlt=4;
constexpr unsigned e0=0x100;
struct Chord {
    unsigned scan=0, mods=0;
    int ss=-1; // -1: pass hardware Shift, 0/1: translated printable character.
    bool same(const Chord& c) const {return scan==c.scan && mods==c.mods;}
    bool operator==(const Chord&) const =default;
};
using Layer=std::array<std::vector<Chord>,count>;
struct Profile {
    std::string name, game;
    Mode mode=Mode::Original;
    std::array<Layer,2> layers;
};
inline constexpr std::wstring_view cyr=L"ЮАБЦДЕФГХИЙКЛМНОПЯРСТУЖВЬЫЗШЭЩЧ";
inline constexpr std::wstring_view plain=L"0123456789:;,-./", upper=L" !\"#¤%&'()*+<=>?";
inline std::wstring name(int id) {
    static constexpr const wchar_t* special[]={L"↖",L"СТР",L"АР2",L"F1",L"F2",L"F3",L"F4",L"F5*",L"ТАБ",L"ПС",L"ВК",L"ЗБ",L"←",L"↑",L"→",L"↓"};
    static constexpr const wchar_t* tail[]={L"Пробел",L"СС",L"УС",L"РУС/ЛАТ",L"СБРОС"};
    if(id<16) return special[id];
    if(id<32) return id==16?L"0":std::wstring(1,plain[id-16])+L" / "+upper[id-16];
    if(id<63) return std::wstring(1,cyr[id-32])+L" / "+wchar_t(id+32);
    return tail[id-63];
}
inline std::wstring purpose(int id,bool en=false) {
    static constexpr const wchar_t* ru[]={L"Курсор в начало экрана",L"Стирание экрана",L"Альтернативный регистр 2 (ESC)",L"Функциональная клавиша",L"Функциональная клавиша",L"Функциональная клавиша",L"Функциональная клавиша",L"Резерв в ПЗУ, без колпачка на рис. 5",L"Табуляция",L"Перевод строки",L"Возврат каретки (ввод)",L"Забой",L"Курсор влево",L"Курсор вверх",L"Курсор вправо",L"Курсор вниз"};
    static constexpr const wchar_t* eg[]={L"Home cursor",L"Clear screen",L"Escape",L"Function key",L"Function key",L"Function key",L"Function key",L"ROM extension, no key on fig. 5",L"Tab",L"Line feed",L"Carriage return / Enter",L"Delete back",L"Cursor left",L"Cursor up",L"Cursor right",L"Cursor down"};
    if(id<16) return en?eg[id]:ru[id];
    if(id<32) return en?L"Number or punctuation":L"Цифра или знак";
    if(id<63) return en?L"Character in the selected RK alphabet":L"Буква или знак выбранного алфавита РК";
    static constexpr const wchar_t* rt[]={L"Две параллельные клавиши пробела",L"Смена регистра символа",L"Управляющий символ",L"Моментный контакт переключения алфавита",L"Аппаратный сброс компьютера"};
    static constexpr const wchar_t* et[]={L"Two parallel space switches",L"Character shift",L"Control character",L"Momentary alphabet select switch",L"Hardware reset"};
    return en?et[id-63]:rt[id-63];
}
inline std::wstring effect(int id,bool en=false) {
    if(id>=shift) return id==alphabet?(en?L"The Monitor changes alphabet on release.":L"МОНИТОР переключает алфавит после отпускания."):
        id==reset?(en?L"Outside the matrix.":L"Отдельная цепь сброса."):(en?L"Hold together with a character key.":L"Удерживайте вместе с основной клавишей.");
    if(id>=32 && id<63) return en?L"СС selects the other alphabet. УС produces a control code.":L"СС выбирает другой алфавит, УС формирует управляющий код.";
    if(id>=16 && id<32) return en?L"СС selects the paired symbol. УС keeps the unshifted symbol.":L"СС выбирает парный знак. УС сохраняет основной знак.";
    return en?L"Monitor translates this contact using its special-key table.":L"В МОНИТОРе действует таблица специальных кодов.";
}
inline std::wstring wire(int id) {
    if(id==reset) return L"RESET";
    if(id>=shift) return L"PC"+std::to_wstring(id-59);
    return L"PA"+std::to_wstring(id/8)+L" / PB"+std::to_wstring(id%8);
}
// Figure 5, Radio 6/1986. Horizontal units are half a key. Both wide
// bottom switches are wired to the same matrix position (figure 4).
struct Cap {int key,x,y,w;};
inline const std::vector<Cap>& caps() {
    static const auto result=[] {
        std::vector<Cap> out;
        auto row=[&](int x,int y,std::initializer_list<int> ids){for(int id:ids){out.push_back({id,x,y,2});x+=2;}};
        row(0,0,{27,17,18,19,20,21,22,23,24,25,16,29,8,9});
        row(1,1,{42,35,53,43,37,46,39,59,61,58,40,26,10});
        row(0,2,{control,38,57,55,33,48,50,47,44,36,54,60,30,11});
        row(1,3,{shift,49,62,51,45,41,52,56,34,32,28,31,alphabet});
        out.push_back({63,10,4,4});out.push_back({63,14,4,4});
        row(30,0,{0,3,1});row(30,1,{12,13,14});row(30,2,{4,5,6});
        out.push_back({15,30,3,4});out.push_back({2,34,3,2});
        return out;
    }();return result;
}
inline constexpr unsigned letterScan[]={0x1e,0x30,0x2e,0x20,0x12,0x21,0x22,0x23,0x17,0x24,0x25,0x26,0x32,0x31,0x18,0x19,0x10,0x13,0x1f,0x14,0x16,0x2f,0x11,0x2d,0x15,0x2c};
inline int modifier(unsigned scan) {
    if(scan==0x2a||scan==0x36) return modShift;
    if(scan==0x1d||scan==0x11d) return modCtrl;
    if(scan==0x38||scan==0x138) return modAlt;
    return 0;
}
inline void common(Layer& l) {
    constexpr unsigned special[]={0x147,0x152,1,0x3b,0x3c,0x3d,0x3e,0x3f,0x0f,0x14f,0x1c,0x0e,0x14b,0x148,0x14d,0x150};
    for(int id=0;id<16;++id) l[id].push_back({special[id]});
    l[10].push_back({0x11c}); l[shift]={{0x2a},{0x36}};l[control]={{0x1d},{0x11d}};
    l[alphabet]={{0x3a}}; l[63]={{0x39}}; l[reset]={{0x58}};
    // Independent keypad positions, including when Num Lock changes VK codes.
    constexpr unsigned pad[]={0x52,0x4f,0x50,0x51,0x4b,0x4c,0x4d,0x47,0x48,0x49};
    for(int i=0;i<10;++i) l[16+i].push_back({pad[i]});
}
inline void original(Layer& l) {
    for(int i=0;i<10;++i) l[16+i].insert(l[16+i].begin(),{unsigned(i?i+1:11)});
    constexpr unsigned keys[]={0x1b,0x29,0x0d,0x0c,0x2b,0x35,0x34};
    for(int i=0;i<7;++i) l[26+i].push_back({keys[i]});
    constexpr int ids[]={42,35,53,43,37,46,39,59,61,58,40,38,57,55,33,48,50,47,44,36,54,60,49,62,51,45,41,52,56,34};
    constexpr unsigned scans[]={16,17,18,19,20,21,22,23,24,25,26,30,31,32,33,34,35,36,37,38,39,40,44,45,46,47,48,49,50,51};
    for(size_t i=0;i<std::size(ids);++i) l[ids[i]].push_back({scans[i]});
}
inline void phonetic(Layer& l) {
    for(int i=0;i<10;++i) l[16+i].insert(l[16+i].begin(),{unsigned(i?i+1:11)});
    constexpr unsigned punctuation[]={0x0d,0x27,0x33,0x0c,0x34,0x35,0x29};
    for(int i=0;i<7;++i) l[26+i].push_back({punctuation[i]});
    for(int i=0;i<26;++i) l[33+i].push_back({letterScan[i]});
    l[59]={{0x1a}};l[60]={{0x2b}};l[61]={{0x1b}};l[62]={{0x28}};
}
struct Stroke {int key=-1,ss=-1;};
inline Stroke character(wchar_t c,bool rus) {
    if(c==L' ') return {63,0};
    auto i=cyr.find(c);if(i!=cyr.npos) return {32+int(i),rus?0:1};
    if(c>=L'@' && c<=L'^') return {int(c)-32,rus?1:0};
    i=plain.find(c);if(i!=plain.npos) return {16+int(i),0};
    if(c==L'$') c=L'¤';
    i=upper.find(c);return i==upper.npos?Stroke{}:Stroke{16+int(i),1};
}
inline void modern(Layer& l,bool rus) {
    auto add=[&](unsigned scan,wchar_t c,unsigned mods=0){
        auto s=character(c,rus);
        if(s.key<0)return;
        auto& bindings=l[s.key];
        if(scan>=2 && scan<=11 && !mods)bindings.insert(bindings.begin(),{scan,mods,s.ss});
        else bindings.push_back({scan,mods,s.ss});
    };
    constexpr std::wstring_view latin=L"QWERTYUIOP[]ASDFGHJKL;'ZXCVBNM,./";
    constexpr std::wstring_view latinUpper=L"QWERTYUIOP{}ASDFGHJKL:\"ZXCVBNM<>?";
    constexpr std::wstring_view russian=L"ЙЦУКЕНГШЩЗХЪФЫВАПРОЛДЖЭЯЧСМИТЬБЮ.";
    constexpr unsigned scans[]={16,17,18,19,20,21,22,23,24,25,26,27,30,31,32,33,34,35,36,37,38,39,40,44,45,46,47,48,49,50,51,52,53};
    for(size_t i=0;i<std::size(scans);++i) {
        wchar_t a=rus?russian[i]:latin[i], b=rus?(a==L'.'?L',':a):latinUpper[i];
        add(scans[i],a);add(scans[i],b,modShift);
    }
    std::wstring_view shiftDigits=rus?L")!\"№;%:?*(":L")!@#$%^&*(";
    for(int i=0;i<10;++i){unsigned sc=i?i+1:11;add(sc,L'0'+i);add(sc,shiftDigits[i],modShift);}
    add(0x0c,L'-');add(0x0d,L'=');add(0x0d,L'+',modShift);add(0x2b,L'\\');
}
inline Profile preset(Mode mode,std::string name) {
    Profile p{std::move(name),{},mode,{}};
    for(int r=0;r<2;++r) {
        auto& l=p.layers[r];common(l);
        if(mode==Mode::Original) original(l);
        else if(mode==Mode::Modern) modern(l,r!=0);
        else phonetic(l);
    }
    return p;
}
inline std::optional<std::pair<int,Chord>> resolve(const Layer& layer,unsigned scan,unsigned mods) {
    std::optional<std::pair<int,Chord>> best;
    int priority=-1;
    for(int id=0;id<count;++id) for(auto c:layer[id]) {
        if(c.scan!=scan || (mods&c.mods)!=c.mods) continue;
        if(c.ss>=0 && (mods&modShift) && !(c.mods&modShift)) continue;
        int weight=int(bool(c.mods&1))+int(bool(c.mods&2))+int(bool(c.mods&4));
        if(weight>priority) {priority=weight;best={{id,c}};}
    }
    return best;
}
inline bool reserved(Chord c) {
    return (c.scan>=0x40 && c.scan<=0x44) || c.scan==0x57 || c.scan==0x58 ||
           c.scan==0x137 || c.scan==0x145 || c.scan==0x15b || c.scan==0x15c ||
           ((c.mods&modAlt) && (c.scan==0x3e || c.scan==0x0f || c.scan==0x39 || c.scan==1)) ||
           ((c.mods&(modCtrl|modAlt))==(modCtrl|modAlt) && c.scan==0x153) ||
           ((c.mods&modCtrl) && c.scan==1);
}
inline void unbind(Layer& l,Chord c) {
    for(auto& v:l) std::erase_if(v,[&](Chord a){return a.same(c);});
}
inline Profile klad() {
    auto p=preset(Mode::Custom,"Клад · WASD");p.game="KLAD.RK";
    constexpr int ids[]={13,12,15,14};
    constexpr unsigned scans[]={0x11,0x1e,0x1f,0x20};
    for(auto& l:p.layers) for(int i=0;i<4;++i) {
        unbind(l,{scans[i]});l[ids[i]].push_back({scans[i]});
    }
    return p;
}
}
