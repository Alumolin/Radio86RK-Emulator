#pragma once
#include "platform.hpp"
#include "debugger/debug.hpp"
#include "ui/video.hpp"
#include <memory>
#include <chrono>
#include <cwctype>

namespace host {
namespace kb { void installed(); }
inline std::unique_ptr<Machine> computer;
inline bool layoutRus(){return computer && computer->keyboardLayoutRus();}
inline Debugger debug;
inline HWND debugWindow=nullptr,asmWindow=nullptr;
inline Display display;
inline unsigned ramKB=32;
inline int speed=1;
inline bool sound=true,fullscreen=false,tapeAudio=false;
inline double timeCredit=0;
using Clock=std::chrono::steady_clock;
inline Clock::time_point lastTick;
inline void syncClock() {lastTick=Clock::now();timeCredit=0;}
inline void redraw() {if(window) InvalidateRect(window,nullptr,FALSE);}
inline void dirtyDisplay();
inline void install(std::unique_ptr<Machine> candidate) {
    computer=std::move(candidate);ramKB=computer->bus.memory.kib;kb::installed();
    debug.until.reset();debug.skip.reset();debug.paused=false;
    syncClock();dirtyDisplay();
}
inline void power(unsigned kib) {
    auto candidate=std::make_unique<Machine>(loadFirmware(home/L"rom",kib),kib);
    candidate->boot();install(std::move(candidate));
}
inline std::wstring title() {return L"Radio86RK Emulator — "+std::to_wstring(ramKB)+L" KB";}
inline std::wstring ext(fs::path f) {
    auto s=f.extension().wstring();for(auto& c:s)c=wchar_t(std::towlower(c));return s;
}
inline void program(const Tape& image,word entry) {
    auto f=computer?computer->bus.firmware:loadFirmware(home/L"rom",ramKB);
    auto next=std::make_unique<Machine>(f,ramKB);
    next->boot();next->launch(image,entry);install(std::move(next));
}
inline void readSettings() {
    english=ini(L"English",0,0,1);ramKB=ini(L"RAM",32,16,32)==16?16:32;
    speed=ini(L"Speed",1,0,4);sound=ini(L"Sound",1,0,1);tapeAudio=ini(L"TapeAudio",0,0,1);
    display.palette=Palette(ini(L"Palette",0,0,3));display.glow=ini(L"Glow",20,0,100);
    display.brightness=ini(L"Brightness",100,25,150);display.contrast=ini(L"Contrast",100,25,150);
    display.scale=ini(L"Scale",0,0,3);display.scanlines=ini(L"Scanlines",1,0,1);
}
inline void persist() {
    bool ok=true;
    for(auto [k,v]:std::initializer_list<std::pair<const wchar_t*,int>>{
        {L"English",english},{L"RAM",int(ramKB)},{L"Speed",speed},{L"Sound",sound},{L"TapeAudio",tapeAudio},
        {L"Palette",int(display.palette)},{L"Glow",display.glow},{L"Brightness",display.brightness},
        {L"Contrast",display.contrast},{L"Scale",display.scale},{L"Scanlines",display.scanlines}}) ok&=store(k,v);
    if(!ok) throw std::runtime_error("Cannot write settings.ini in the portable folder");
}
struct Game {std::wstring title;fs::path path;};
inline std::vector<Game> catalog;
inline void scanCatalog() {
    catalog={
        {tr(L"Клад",L"Klad"),L"KLAD.RK"},{tr(L"Ксоникс",L"Xonix"),L"XONIX.GAM"},
        {tr(L"Стакан",L"Stakan"),L"E_STAKAN.RKR"},{tr(L"Питон",L"Python"),L"PITON.GAM"},
        {tr(L"Диверсант",L"Diversant"),L"DIVERSE.GAM"},{tr(L"Тетрис",L"Tetris"),L"TETRIS.GAM"}};
    std::error_code ec;std::vector<Game> extra;
    for(auto const& file:fs::directory_iterator(home/L"games",ec)) {
        auto name=file.path().filename();auto e=ext(name);
        if(!file.is_regular_file(ec) || (e!=L".rk" && e!=L".rkr" && e!=L".gam")) continue;
        bool known=std::any_of(catalog.begin(),catalog.end(),[&](auto& g){return !_wcsicmp(g.path.c_str(),name.c_str());});
        if(!known && extra.size()<2048) extra.push_back({name.stem().wstring(),name});
    }
    std::sort(extra.begin(),extra.end(),[](auto& a,auto& b){return a.title<b.title;});
    catalog.insert(catalog.end(),extra.begin(),extra.end());
}
inline void importLegacy(const fs::path& path) {
    auto bytes=readFile(path,2*1024*1024);
    if(bytes.size()!=1090560 || crc32(bytes)!=0x1fa6ee89u)
        throw std::runtime_error("Choose the original Radio86RK.exe from the previous 32 KB release");
    struct Part {const wchar_t* name;size_t offset,count;uint32_t crc;};
    static constexpr Part parts[]={
        {L"rom/mon32.bin",893536,2048,0xbf1ceea5},{L"rom/font.bin",892512,1024,0xd6d714c3},
        {L"games/KLAD.RK",1066680,13144,0xcc316b0e},{L"games/XONIX.GAM",1079824,2826,0xa275e2c9},
        {L"games/TETRIS.GAM",1082656,1642,0xd52f3da7}};
    for(auto p:parts) {
        auto blob=std::span<const byte>(bytes).subspan(p.offset,p.count);
        if(crc32(blob)!=p.crc) throw std::runtime_error("Damaged legacy file");
        if(!fs::exists(home/p.name)) writeFile(home/p.name,blob);
    }
    power(32);scanCatalog();
}
inline void importROM(HWND owner) {
    auto path=choose(owner,false,L"MONITOR / previous Radio86RK.exe\0*.bin;*.rom;*.exe\0*.*\0*.*\0",nullptr,
                     tr(L"Выберите ПЗУ МОНИТОРа или прежний Radio86RK.exe",L"Select a monitor ROM or the previous Radio86RK.exe"));
    if(path.empty()) return;
    if(ext(path)==L".exe") {importLegacy(path);return;}
    auto mon=readFile(path,2048);
    if(mon.size()!=2048) throw std::runtime_error("Expected a 2 KiB monitor ROM");
    const auto checksum=crc32(mon);
    unsigned kib=checksum==0xfd8a4cafu?16:checksum==0xbf1ceea5u?32:ramKB;
    if(checksum!=0xfd8a4cafu && checksum!=0xbf1ceea5u) {
        Fields size{tr(L"Конфигурация ПЗУ",L"ROM configuration"),tr(L"ОЗУ в КБ (16 или 32)",L"RAM in KiB (16 or 32)"),L"",std::to_wstring(kib),L""};
        if(!ask(owner,size)) return;
        if(size.a!=L"16" && size.a!=L"32") throw std::runtime_error("Expected 16 or 32 KiB");
        kib=size.a==L"16"?16:32;
    }
    Bytes font;
    if(fs::exists(home/L"rom/font.bin")) font=readFile(home/L"rom/font.bin",2048);
    if(font.size()!=1024 && font.size()!=2048) {
        auto path2=choose(owner,false,L"Font ROM\0*.bin;*.rom;*.fnt\0*.*\0*.*\0",nullptr,
                         tr(L"Выберите ПЗУ знакогенератора",L"Select the character generator ROM"));
        if(path2.empty()) return;
        font=readFile(path2,2048);
        if(font.size()!=1024 && font.size()!=2048) throw std::runtime_error("Expected a 1 or 2 KiB font ROM");
    }
    writeFile(home/L"rom/font.bin",font);writeFile(home/L"rom"/(kib==16?L"mon16.bin":L"mon32.bin"),mon);
    power(kib);
}
}
