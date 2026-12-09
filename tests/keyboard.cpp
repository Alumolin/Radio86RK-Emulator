#include "core/machine.hpp"
#include "formats/files.hpp"
#include "input/router.hpp"
#include "input/reference.hpp"
#include <codecvt>
#include <iostream>
#include <locale>
#include <numeric>

using namespace rk;
using namespace rk::keys;

namespace {
void check(bool value,const char* message) {
    if(!value)throw std::runtime_error(message);
}
template<class F> void mustReject(F run) {
    try {run();} catch(const std::exception&) {return;}
    throw std::runtime_error("Invalid keyboard settings accepted");
}
int mapped(const Profile& p,bool rus,unsigned scan,unsigned mods=0) {
    auto key=resolve(p.layers[rus],scan,mods);
    return key?key->first:-1;
}
bool released(const Keyboard& k) {
    return k.modifiers==0 && k.rows==std::array<byte,8>{};
}
void contacts() {
    Machine machine(Firmware{});auto& b=machine.bus;
    b.write(0x8003,0x8a);
    Router input;auto p=preset(Mode::Original,"RK");
    std::array<int,67> capCount{};
    for(const auto& cap:caps()) {
        check(cap.x>=0 && cap.x+cap.w<=36 && cap.y>=0 && cap.y<5,"cap geometry");
        ++capCount.at(cap.key);
    }
    check(caps().size()==67 && capCount[63]==2 && capCount[7]==0,"original double space and spare F5");
    for(int id=0;id<67;++id) {
        check(id==7 || id==63 || capCount[id]==1,"missing original key");
        check(!p.layers[0][id].empty(),"original physical binding missing");
        unsigned sc=p.layers[0][id][0].scan;
        for(bool mouse:{false,true}) {
            if(mouse) input.pointer(b.keyboard,id,true); else input.physical(b.keyboard,p,false,sc,true);
            check(b.keyboard.pressed(id),"on-screen contact state");
            for(int a=0;a<8;++a) {
                b.write(0x8000,byte(~(1u<<a)));
                auto expected=id<64 && id/8==a?byte(~(1u<<(id%8))):byte(255);
                check(b.read(0x8001)==expected,"wrong PB line");
            }
            check((b.read(0x8002)&0xe0)==(id<64?0xe0:(0xe0&~(32<<(id-64)))),"wrong PC line");
            if(mouse)input.pointer(b.keyboard,id,false);else input.physical(b.keyboard,p,false,sc,false);
            check(released(b.keyboard) && b.read(0x8001)==255,"contact release");
        }
    }
    b.keyboard.key(0,true);b.keyboard.key(8,true);b.keyboard.key(9,true);
    check(b.keyboard.columns(0xfe)==0xfc && !b.keyboard.pressed(1),"three-corner keyboard matrix");
    b.write(0x8003,7);check(b.rusLamp(),"PC3 set via BSR");
    b.write(0x8003,6);check(!b.rusLamp(),"PC3 cleared via BSR");
    b.write(0x8003,0x9b);b.write(0x8002,8);check(!b.rusLamp(),"floating input is not a driven lamp");
}
void ownership() {
    Profiles profiles;auto p=profiles.current();Keyboard k;Router r;
    auto key=[&](unsigned sc,bool down){return r.physical(k,p,false,sc,down);};
    check(key(0x12,true).fresh && !key(0x12,true).fresh && k.pressed(53),"typematic");
    r.pointer(k,53,true);key(0x12,false);check(k.pressed(53),"mouse outlives physical key");r.pointer(k,53,false);
    key(0x12,true);r.pointer(k,53,true);r.pointer(k,53,false);check(k.pressed(53),"physical key outlives mouse");
    key(0x2a,true);key(0x36,true);key(0x2a,false);check(k.pressed(shift),"right Shift still held");
    key(0x1d,true);key(0x11d,true);key(0x11d,false);check(k.pressed(control),"left Ctrl still held");
    key(0x38,true);key(0x138,true);key(0x38,false);check((r.mods()&modAlt)!=0,"right Alt still held");
    r.clear(k);check(released(k) && !r.mods(),"focus loss");
    key(0x1c,true);key(0x11c,true);key(0x1c,false);check(k.pressed(10),"main and keypad Enter");key(0x11c,false);
    r.pointer(k,shift,true,true);r.pointer(k,shift,false,true);
    r.pointer(k,control,true,true);r.pointer(k,control,false,true);
    check(k.pressed(shift) && k.pressed(control),"one-shot mouse modifiers");
    r.pointer(k,53,true);check(k.pressed(53)&&k.pressed(shift)&&k.pressed(control),"latched combination");
    r.pointer(k,53,false);check(released(k),"one-shot consumption");
    key(0x1d,true);r.pointer(k,53,true);r.cancelPointer(k);check(k.pressed(control)&&!k.pressed(53),"capture loss preserves physical inputs");key(0x1d,false);
    r.pointer(k,alphabet,true,true);r.pointer(k,alphabet,false,true);check(released(k),"RUS/LAT is momentary");
    k.key(53,true);r.adopt(k);key(0x12,false);check(released(k),"release snapshot contact");
    for(auto& layer:p.layers)layer[14].push_back({0x12,modCtrl});
    key(0x1d,true);key(0x12,true);check(k.pressed(14)&&!k.pressed(53)&&!k.pressed(control),"most-specific chord consumes its PC modifier");
    key(0x1d,false);key(0x12,false);check(released(k),"chord release after modifier release");
}
void layouts() {
    Profiles ps;auto& orig=ps.items[0];auto& modern=ps.items[1];auto& phon=ps.items[2];
    for(bool rus:{false,true}){
        check(mapped(orig,rus,0x12)==53 && mapped(phon,rus,0x16)==53,"U in historical and phonetic profiles");
        check(mapped(orig,rus,0x16)==39 && mapped(orig,rus,0x48)==24 && mapped(orig,rus,0x148)==13,"scan position and E0");
        check(mapped(phon,rus,0x30)==34 && mapped(phon,rus,0x20)==36 && mapped(phon,rus,0x1e)==33,"A B D phonetics");
    }
    check(mapped(modern,false,0x16)==53 && mapped(modern,true,0x12)==53,"U in modern mode");
    check(mapped(modern,true,0x29)==-1 && mapped(modern,true,0x1b)==-1,"unsupported Yo/hard sign");
    Router r;Keyboard k;
    r.physical(k,modern,false,0x2a,true);r.physical(k,modern,false,0x03,true);
    check(k.pressed(32) && !k.pressed(shift),"QWERTY Shift+2 produces @");
    r.physical(k,modern,true,0x03,false);check(k.pressed(shift),"release uses original binding across lamp transition");
    r.physical(k,modern,false,0x35,true);check(k.pressed(31)&&k.pressed(shift),"Shift+/ produces ?");
    check(reserved({0x58})&&reserved({0x3e,modAlt})&&!reserved({0x3b}),"fixed system shortcuts");
}
void profilesAndHelp() {
    Profiles ps;auto saved=ps.save();check(Profiles::load(saved).save()==saved,"default profile round trip");
    ps.manual(2);ps.game("klad.rk");check(ps.current().game=="KLAD.RK"&&mapped(ps.current(),false,0x20)==14,"auto Klad profile");
    check(Profiles::load(ps.save()).active()==2,"temporary profile not persisted");
    ps.game("");check(ps.active()==2,"restore manual profile");
    auto custom=ps.current();custom.name="Клавиатура 1";custom.game.clear();
    for(auto& layer:custom.layers){unbind(layer,{0x2f});layer[53].push_back({0x2f});}
    ps.add(custom);auto copy=Profiles::load(ps.save());
    check(copy.current().name==custom.name && mapped(copy.current(),true,0x2f)==53,"remap persists");
    auto row=entry(copy.current(),false,53);
    check(row[2]==L"U" && row[3]==L"V" && row[4].find(L"PA6 / PB5")!=row[4].npos,"help alternatives/coordinate");
    check(tooltip(copy.current(),false,53).find(L"U, V")!=std::wstring::npos,"tooltip after remapping");
    std::vector<int> ids(count);std::iota(ids.begin(),ids.end(),0);
    auto md=markdown(copy.current(),false,ids);
    check(std::count(md.begin(),md.end(),L'\n')==count+2 && md.find(L"У / U")!=md.npos,"full Markdown export");
    std::ostringstream out;Profiles::write(out,custom);std::istringstream in(out.str());
    check(Profiles::read(in).layers==custom.layers,"portable profile export/import");
    mustReject([&]{ps.add(custom);});
    for(auto bad:{"profile 0 \"p\" \"\"\nkey 0 0 18 0 -1\nkey 0 1 18 0 -1\nend\n",
                  "profile 0 \"p\" \"\"\nkey 0 2 88 0 -1\nend\n",
                  "profile 0 \"p\" \"\"\nkey 2 5 1 0 -1\nend\n",
                  "profile 1 \"p\" \"\"\n"})mustReject([&]{std::istringstream src(bad);Profiles::read(src);});
    ps.toggle={0x12};mustReject([&]{Profiles::load(ps.save());});
}
void exportReference() {
    Profiles ps;std::vector<int> ids(count);std::iota(ids.begin(),ids.end(),0);
    std::wstring result=L"## Заводские назначения оригинальной РК\n\n"+markdown(ps.items[0],false,ids);
    result+=L"\n## Соответствия в других раскладках\n\n| Клавиша РК | QWERTY (LAT) | ЙЦУКЕН (РУС) | Фонетическая | Клад · WASD |\n|---|---|---|---|---|\n";
    for(int id:ids){
        result+=L"| "+escapeCell(name(id))+L" |";
        for(auto [profile,rus]:{std::pair{1,false},std::pair{1,true},std::pair{2,false},std::pair{4,false}}){
            auto s=bindings(ps.items[profile],rus,id);result+=L" "+(s.empty()?L"—":escapeCell(s))+L" |";
        }
        result+=L"\n";
    }
    std::cout<<std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.to_bytes(result);
}
void directProgram() {
    Machine m(Firmware{});auto& b=m.bus;Router r;Profiles ps;
    b.write(0x8003,0x8a);m.cpu.pc=0xfe84;
    b.write(0x8003,7);check(m.keyboardLayoutRus(),"alternate ROM can select RUS via PC3");
    b.write(0x8003,6);check(!m.keyboardLayoutRus(),"alternate ROM can select LAT via PC3");
    b.memory.shadow=false;
    // The guest enables mode 0, drives PA6 low, samples PB and PC, and saves both bytes.
    m.load(0,Bytes{0x3e,0x8a,0x32,3,0x80,0x3e,0xbf,0x32,0,0x80,0x3a,1,0x80,0x32,0,0x20,
                   0x3a,2,0x80,0x32,1,0x20,0x76});
    auto run=[&](byte pb,byte mods){m.cpu.pc=0;m.cpu.halted=false;m.run(200);
        check(m.cpu.halted && b.memory.ram[0x2000]==pb && (b.memory.ram[0x2001]&0xe0)==mods,"guest read from 8255");};
    run(0xff,0xe0);
    r.physical(b.keyboard,ps.current(),false,0x12,true);r.pointer(b.keyboard,control,true);run(0xdf,0xa0);
    r.pointer(b.keyboard,control,false);r.physical(b.keyboard,ps.current(),false,0x12,false);run(0xff,0xe0);
    r.pointer(b.keyboard,53,true);run(0xdf,0xe0);
}
std::string screen(const Machine& m) {
    std::string s;auto& f=m.bus.crt.front;
    for(int y=0;y<f.rows();++y){for(int x=0;x<f.cols();++x)s+=char(f.cells[y*128+x].symbol);s+='\n';}
    return s;
}
void tap(Machine& m,Router& r,const Profile& p,unsigned sc) {
    r.physical(m.bus.keyboard,p,m.keyboardLayoutRus(),sc,true);m.run(100000);
    r.physical(m.bus.keyboard,p,m.keyboardLayoutRus(),sc,false);m.run(100000);
}
byte callScan(Machine& m) {
    constexpr word sentinel=0x2100;
    m.cpu.sp=0x2300;m.bus.write(m.cpu.sp,byte(sentinel));m.bus.write(m.cpu.sp+1,byte(sentinel>>8));m.cpu.pc=0xf81b;
    for(int i=0;i<12000 && m.cpu.pc!=sentinel;++i)m.step();
    check(m.cpu.pc==sentinel,"guest Monitor scan timeout");return m.cpu.r[7];
}
void monitorInput(const fs::path& path,int kib) {
    Machine m(loadFirmware(path/"rom",kib),kib);m.boot();Router r;Profiles ps;
    check(m.knownGetc && m.knownLampScan,"stock firmware signature");
    auto checkScans=[&](bool russian){
        bool blanked=false,restored=false;
        for(int i=0;i<20000;++i){
            m.step();
            check(m.keyboardLayoutRus()==russian,"alphabet changed during idle Monitor polling");
            if(m.cpu.pc==0xfe84 && !m.bus.rusLamp())blanked=true;
            if(m.cpu.pc==0xfe8e && m.bus.rusLamp()==russian)restored=true;
        }
        check(blanked && restored,"both phases of a real Monitor keyboard scan");
    };
    checkScans(false);
    // Exercise the complete prompt / GETC / keyboard / display path before using F81B as a probe.
    tap(m,r,ps.items[2],0x16);m.run(clockHz/8);
    check(m.lastMonitorKey==0x55 && screen(m).find("-->U")!=std::string::npos,"physical U through original GETC");
    tap(m,r,ps.current(),0x3a);m.run(clockHz/8);
    checkScans(true);
    r.pointer(m.bus.keyboard,53,true);m.run(110000);r.pointer(m.bus.keyboard,53,false);m.run(100000);
    check(m.lastMonitorKey==0x75,"mouse Cyrillic U through original GETC");
    tap(m,r,ps.current(),0x3a);m.run(clockHz/8);checkScans(false);
    constexpr byte special[]={0x0c,0x1f,0x1b,0,1,2,3,4,0x09,0x0a,0x0d,0x7f,0x08,0x19,0x18,0x1a};
    for(int id=0;id<64;++id) {
        r.pointer(m.bus.keyboard,id,true);
        byte expected=id<16?special[id]:id<32?byte(plain[id-16]):id<63?byte(id+32):0x20;
        check(callScan(m)==expected,"all matrix positions through Monitor F81B");
        r.pointer(m.bus.keyboard,id,false);check(callScan(m)==0xff,"Monitor sees release");
    }
    r.physical(m.bus.keyboard,ps.current(),false,0x1d,true);r.pointer(m.bus.keyboard,53,true);
    check(callScan(m)==0x15,"physical Ctrl and mouse U through ROM");
    r.clear(m.bus.keyboard);r.physical(m.bus.keyboard,ps.current(),false,0x36,true);r.pointer(m.bus.keyboard,53,true);
    check(callScan(m)==0x75,"physical right Shift and mouse U through ROM");
    r.clear(m.bus.keyboard);r.pointer(m.bus.keyboard,alphabet,true);
    check(callScan(m)==0xfe,"RUS/LAT is a real contact");
}
void gameInput(const fs::path& path,const std::string& game) {
    Profiles ps;Router r;Machine m(loadFirmware(path/"rom",32));m.boot();
    auto t=Tape::parse(readFile(path/"games"/game));m.launch(t,t.start);m.run(clockHz*3);
    auto see=[&](std::string_view s){return screen(m).find(s)!=std::string::npos;};
    auto& p=ps.items[2];
    if(game=="KLAD.RK"){
        ps.game(game);auto& gameProfile=ps.current();tap(m,r,gameProfile,0x1c);m.run(clockHz);
        check(see("%%%%%%%%%%"),"Klad maze");
        auto x=m.bus.peek(0x0ad4);
        r.physical(m.bus.keyboard,gameProfile,false,0x20,true);
        bool readRight=false,moved=false;
        for(int i=0;i<180000 && !(readRight&&moved);++i){m.step();readRight|=m.bus.peek(0x0ad8)==0x18;moved|=m.bus.peek(0x0ad4)>x;}
        check(readRight&&moved,"Klad D -> right -> game reads 18h and player moves");
        r.physical(m.bus.keyboard,gameProfile,false,0x20,false);r.pointer(m.bus.keyboard,12,true);
        bool readLeft=false;for(int i=0;i<180000 && !readLeft;++i){m.step();readLeft=m.bus.peek(0x0ad8)==8;}
        check(readLeft,"Klad mouse left -> game reads 08h");
    }else if(game=="DIVERSE.GAM"){
        tap(m,r,p,0x1c);m.run(9*clockHz);
        check(see("YOU CHOICE")&&see("legkij"),"Diversant difficulty menu");
        tap(m,r,ps.current(),0x12);m.run(clockHz/2);
        check(see("srednij"),"Diversant original position E changes difficulty");
        r.pointer(m.bus.keyboard,53,true);m.run(100000);r.pointer(m.bus.keyboard,53,false);m.run(clockHz/2);
        check(!see("srednij")&&!see("legkij")&&see("YOU CHOICE"),"Diversant mouse U changes difficulty again");
        tap(m,r,p,0x16);m.run(clockHz/2);check(see("legkij"),"Diversant phonetic U cycles to easy");
    }else if(game=="XONIX.GAM"){
        for(unsigned sc:{0x20,0x02,0x02,0x1e,0x1c}){tap(m,r,p,sc);m.run(clockHz);}
        m.run(6*clockHz);check(see("dlq na~ala igry")&&see("\"Z\""),"Xonix start prompt");
        tap(m,r,p,0x2c);m.run(clockHz);check(see("popytki 03"),"Xonix Z starts play");
    }else throw std::runtime_error("Unknown game test");
}
}
int main(int argc,char** argv) {
    if(argc<2)return 2;
    try {
        std::string cmd=argv[1];
        if(cmd=="--reference"){exportReference();return 0;}
        if(cmd=="contacts")contacts();else if(cmd=="ownership")ownership();else if(cmd=="layouts")layouts();
        else if(cmd=="profiles")profilesAndHelp();else if(cmd=="direct")directProgram();else{
            if(argc<3)return 2;fs::path media=argv[2];int kib=cmd=="monitor16"?16:32;
            bool rom=cmd=="monitor16"||cmd=="monitor32";
            if(!fs::exists(media/"rom"/(kib==16?"mon16.bin":"mon32.bin")) || !fs::exists(media/"rom"/"font.bin") ||
               (!rom && !fs::exists(media/"games"/cmd))){std::cout<<"External media not installed\n";return 77;}
            if(rom)monitorInput(media,kib);else gameInput(media,cmd);
        }
        std::cout<<cmd<<" PASS\n";return 0;
    }catch(const std::exception& e){std::cerr<<argv[1]<<": "<<e.what()<<'\n';return 1;}
}
