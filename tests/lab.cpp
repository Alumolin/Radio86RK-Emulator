#include "core/machine.hpp"
#include "debugger/assembler.hpp"
#include "formats/files.hpp"
#include "formats/state.hpp"
#include "formats/wave.hpp"
#include "ui/video.hpp"
#include <iostream>
#include <map>

using namespace rk;
void require(bool ok,const char* reason) {if(!ok) throw std::runtime_error(reason);}
template<class F> void rejected(F f) {
    try {f();} catch(const std::exception&) {return;}
    throw std::runtime_error("Invalid data accepted");
}
void testCpu() {
    Firmware rom{};Machine m(rom);m.bus.memory.shadow=false;
    auto &c=m.cpu;auto &ram=m.bus.memory.ram;
    ram[0]=0xfb;ram[1]=0x76;c.sp=0x100;
    require(c.step()==4 && !c.interrupts && !c.interrupt(0xcf),"EI delay");
    require(c.step()==7 && c.halted && c.interrupts,"EI; HLT");
    require(c.interrupt(0xcf)==11 && c.pc==8 && !c.halted && !c.interrupts && c.sp==0xfe && ram[0xfe]==2,"INTA RST 1");
    for(int op=0;op<256;op++) {
        c.reset();c.sp=0x4000;ram[0]=byte(op);int clocks=c.step();
        require(clocks>=4 && clocks<=18 && (c.f&0x2a)==2,"opcode invariant");
        auto ins=decode(byte(op));require(!ins.text.empty() && ins.bytes>=1 && ins.bytes<=3,"disassembler");
    }
    c.reset();ram[0]=0x3e;ram[1]=0x99;ram[2]=0xc6;ram[3]=1;ram[4]=0x27;
    c.step();c.step();c.step();require(c.r[7]==0 && (c.f&65)==65,"BCD 99 + 01");
    ram[0]=0xcd;ram[1]=0xff;ram[2]=0x0f;c.reset();c.sp=0x200;
    require(c.step()==17 && c.pc==0xfff && ram[0x1fe]==3,"CALL cycles and stack");
}
void testMemory() {
    Firmware rom;rom.monitor.fill(0xa5);Bus b(rom,16);
    require(b.peek(0)==0xa5 && b.peek(0xf800)==0xa5 && b.memory.shadow,"observation preserves overlay");
    b.read(0xf800);b.write(0,9);b.write(0x3fff,23);b.write(0x4000,11);b.write(0xf800,0xfe);
    require(b.peek(0)==9 && b.peek(0x3fff)==23 && b.peek(0x4000)==255 && b.peek(0xf800)==0xa5,"RAM / ROM decode");
    b.write(0x9ff3,0x8a);b.out(0x80,0xfe);b.keyboard.key(1,true);
    require(b.in(0x81)==0xfd,"duplicated port address lines");
    b.crt.status=0x64;require(b.peek(0xcfff)==0x64 && b.read(0xdfff)==0x64 && b.peek(0xc001)==0x44,"status side effects");
}
void testPpi() {
    I8255 p;p.write(0,0xfe);require(p.pins(0)==255,"reset inputs");
    p.write(3,0x8a);p.write(0,0xfe);p.write(1,0);p.write(2,5);
    require(p.pins(0)==0xfe && p.pins(1,0xa5)==0xa5 && p.pins(2,0xb0)==0xb5,"direction masks");
    p.write(3,7);require(p.pins(2,0xb0)==0xbd && p.control==0x8a,"BSR set");
    p.write(3,6);require(p.pins(2,0xb0)==0xb5,"BSR reset");
    p.write(3,0x80);require(p.pins(2)==0,"mode set resets latches");
}
void testKeyboard() {
    Keyboard k;k.key(1,true);k.key(11,true);
    require(k.columns(255)==255 && k.columns(0xfc)==0xf5 && k.columns(0xfe)==0xfd,"matrix rows and held keys");
    k.key(1,false);require(k.columns(0xfc)==0xf7,"independent release");
}
void testDma() {
    I8257 d;d.write(8,0x80);d.write(4,0xfe);d.write(4,0xff);d.write(5,1);d.write(5,0x40);
    word addr=0;require(!d.acknowledge(2,addr),"channel disabled");
    d.write(8,0xa4);
    require(d.acknowledge(2,addr) && addr==0xfffe,"first transfer");
    require(d.acknowledge(2,addr) && addr==0xffff && d.channels[2].address==0xfffe,"terminal count/autoload");
    require(d.read(8)==4 && !d.read(8),"TC latch");
    d.write(8,0x44);d.acknowledge(2,addr);d.acknowledge(2,addr);
    require(!d.acknowledge(2,addr),"TC stop");
}
void testCrt() {
    I8275 v;v.write(1,0);for(int x:{3,1,1,0x40}) v.write(0,byte(x));v.write(1,0x27);
    v.write(1,0x80);v.write(0,1);v.write(0,1);
    int next=0;auto get=[&](byte& b){b=byte(65+next++);return true;};
    // 4 characters + 2 retrace, 2 scanlines -> 16 CPU clocks per row.
    v.tick(16,get);
    require(!v.front.enabled && !v.front.number,"partial frame hidden");
    v.tick(16,get);
    require(v.front.number==1 && v.front.cx==1 && v.front.cells[128+3].symbol=='H',"complete frame");
    require((v.read(1)&0x20) && !(v.read(1)&0x20),"IRQ acknowledgement");
    auto old=v.front.cells[0].symbol;v.tick(32,get);
    require(v.front.cells[0].symbol==old,"front buffer immutable during next row");
    v.write(1,0xe0);auto row=v.row;v.tick(1000,get);require(v.row==row,"preset counters hold");
}
void testFormats() {
    Tape t{0x1234,{0,1,2,254,255}};
    auto good=t.stream();require(Tape::parse(good).data==t.data,"RK roundtrip");
    auto bad=good;bad.back()^=1;rejected([&]{Tape::parse(bad);});
    for(auto list:{Bytes{},Bytes{0xe6},Bytes{0x7f,0xff,0x80,1,0,0,0}, Bytes{0,0,0,0,0,0}}) rejected([&]{Tape::parse(list);});
    Bytes pcm{32,224,32};require(wavePcm(pcmWave(pcm))==pcm,"WAV chunks");
    auto wav=pcmWave(pcm);wav.resize(43);rejected([&]{wavePcm(wav);});
}
void testState() {
    Firmware rom{};Machine m(rom);m.bus.memory.shadow=false;m.bus.memory.ram[0]=0x34;
    m.bus.ppi.write(3,0x80);m.bus.dma.write(4,0x34);m.bus.deck.record();m.run(40000);
    m.bus.keyboard.key(7,true);
    auto data=state::save(m);auto restored=state::restore(data,rom);
    require(state::save(*restored)==data,"snapshot all fields");
    m.run(140000);restored->run(140000);
    require(state::save(m)==state::save(*restored),"deterministic continuation");
    auto wrong=rom;wrong.monitor[0]^=255;rejected([&]{state::restore(data,wrong);});
    data[1200]^=1;rejected([&]{state::restore(data,rom);});
}
void testDebug() {
    Firmware rom{};Machine m(rom);m.bus.memory.shadow=false;m.cpu.sp=0x3000;
    m.load(0,Bytes{0xcd,8,0,0x76,0,0,0,0,0x3e,9,0x32,0,0x20,0xc9});
    Debugger d;d.over(m);for(int i=0;i<10&&!d.paused;i++)d.next(m);
    require(d.paused && m.cpu.pc==3 && m.cpu.sp==0x3000 && m.bus.memory.ram[0x2000]==9,"step over CALL");
    m.cpu.pc=0;d.points.insert(8);d.resume(m);d.next(m);d.next(m);
    require(d.paused && m.cpu.pc==8,"execution breakpoint");
    d.resume(m);m.bus.watch={true,false,true,false,0x2000,0x2000,0};
    d.next(m);d.next(m);require(d.paused && m.bus.watch.where==0x2000 && m.cpu.pc==13,"data watchpoint");
    d.step(m);require(m.cpu.pc==3,"single step RET");
}
void testAssembler() {
    for(const auto& entry:assembly::encodings()) {
        auto source=decode(entry.op,0x34,0x12).text;
        auto p=assembly::assemble(source);
        require(p.block.data.size()==entry.length && p.block.data[0]==entry.op,"opcode roundtrip");
    }
    auto p=assembly::assemble("  ORG 1000H\n  JMP start\n  db 'A;B',0\nstart: LXI H,start\n DW 1234H\n END start");
    require(p.block.start==0x1000 && p.entry==0x1007 && p.block.data==Bytes{0xc3,7,16,65,59,66,0,0x21,7,16,0x34,0x12},"two-pass label and directives");
    rejected([]{assembly::assemble("MVI A,100H");});rejected([]{assembly::assemble("JMP missing");});
    rejected([]{assembly::assemble("HERE: NOP\nHERE: NOP");});
}
void testVideo() {
    Frame f;f.enabled=true;f.cfg={1,0,7,0};f.cx=f.cy=255;f.cells[0].symbol=65;
    std::array<byte,1024> font;font.fill(255);font[65*8+3]=0xe1;
    Display d;auto green=render(f,font,d);require(green.rgb.size()==192,"scanline geometry");
    for(auto p:{Palette::Amber,Palette::White,Palette::Digital}) {
        d.palette=p;require(render(f,font,d).rgb!=green.rgb,"palette");
    }
    auto digital=render(f,font,d);d.glow=0;d.scanlines=false;
    require(digital.rgb==render(f,font,d).rgb && digital.h==8,"digital bypass");
    d.palette=Palette::Green;auto off=render(f,font,d);d.glow=100;
    require(off.rgb!=render(f,font,d).rgb,"spatial glow");
}
void text(Machine& m,std::string cmd) {
    for(char c:cmd) {
        unsigned key=c>='A'&&c<='Z'?33+c-'A':c>='0'&&c<='9'?16+c-'0':
                     c==','?28:c=='.'?30:10;
        m.keyStroke(key);
    }
}
std::string screen(const Frame& f) {
    std::string s;
    for(int y=0;y<f.rows();y++) {
        for(int x=0;x<f.cols();x++) s+=char(f.cells[y*128+x].symbol);
        s+='\n';
    }
    return s;
}
void integration(std::string name,const fs::path& media) {
    unsigned kb=name=="monitor16"?16:32;
    Machine m(loadFirmware(media/"rom",kb),kb);m.boot();
    auto visible=[&](std::string_view t){return screen(m.bus.crt.front).find(t)!=std::string::npos;};
    require(visible("radio-86rk") && visible("-->"),"ROM boot");
    if(name=="monitor16" || name=="monitor32") {
        text(m,"M1000\n3E\n2A\n32\n00\n20\nC3\n6C\nF8\n.");
        text(m,"G1000\n");require(m.bus.memory.ram[0x2000]==0x2a,"machine code entered via M, executed via G");
        text(m,"D1000,1007\n");require(visible("3E 2A 32 00 20 C3 6C F8"),"ROM dump D");
        m.reset();m.boot();require(visible("-->") && m.bus.memory.ram[0x2000]==0x2a,"hardware reset retains RAM");
    } else if(name=="cassette") {
        m.bus.memory.ram[0x1000]=0xfa;
        m.bus.deck.record();text(m,"O1000,1002\n");m.run(clockHz*4);m.bus.deck.mode=Cassette::Stop;
        auto t=decodeRecording(m.bus.deck.recorded);
        require(t.start==0x1000 && t.data==Bytes{0xfa,0,0},"O generates Manchester pulses on PC0");
        auto pcm=wavePcm(pcmWave(m.bus.deck.recorded));
        for(bool raw:{false,true}) {
            if(raw) m.bus.deck.mount(pcm); else m.bus.deck.mountBlock(t);
            m.bus.memory.ram[0x1000]=0;
            text(m,"I\n");m.bus.deck.play();m.run(clockHz*8);
            require(m.bus.memory.ram[0x1000]==0xfa,"original I reads signal at PC4");
        }
    } else if(name=="stable-display") {
        // Poll asynchronously near 60, 120 and 144 Hz. Only the hardware cursor may blink.
        auto &v=m.bus.crt;
        Display d;d.palette=Palette::Digital;
        auto baseline=render(v.front,m.bus.firmware.glyph,d);
        for(int hostHz:{60,120,144}) for(int i=0;i<hostHz;++i) {
            m.run(clockHz/hostHz);auto image=render(v.front,m.bus.firmware.glyph,d);
            require(image.w==baseline.w && image.h==baseline.h,"stable frame geometry");
            for(int y=0;y<image.h;++y) for(int x=0;x<image.w;++x)
                if(x/6!=v.front.cx || y/v.front.lines()!=v.front.cy)
                    require(image.rgb[y*image.w+x]==baseline.rgb[y*image.w+x],"unexpected pixel change");
        }
    } else {
        auto t=Tape::parse(readFile(media/"games"/name));m.launch(t,t.start);m.run(clockHz*3);
        const std::map<std::string,std::string> title={{"KLAD.RK","1987"},{"XONIX.GAM","M I C R O N"},
           {"TETRIS.GAM","urowenx"},{"DIVERSE.GAM","harxkow"},{"PITON.GAM","piton"},{"E_STAKAN.RKR","EILUTES"}};
        require(visible(title.at(name)),"game screen");
        if(name=="KLAD.RK") {
            text(m,"\n");m.run(clockHz);require(visible("%%%%%%%%%%"),"Klad maze");
        }
        if(name=="DIVERSE.GAM") {
            require(visible("1989"),"Diverse title year");
            auto intro=screen(m.bus.crt.front);text(m,"\n");m.run(clockHz);
            require(intro!=screen(m.bus.crt.front),"Diverse accepts input");
        }
        if(name=="PITON.GAM") {text(m,"5\n");m.run(clockHz/3);require(visible("dlina - 001"),"Piton starts");}
        if(name=="E_STAKAN.RKR") require(m.bus.dma.channels[3].address==0x6000,"game moves video RAM");
        auto snap=state::save(m);auto copy=state::restore(snap,m.bus.firmware);
        copy->run(clockHz/4);m.run(clockHz/4);
        require(state::save(*copy)==state::save(m),"game resumes deterministically");
    }
}
int main(int argc,char** argv) {
    try {
        if(argc<2) return 2;
        const std::map<std::string,void(*)()> tests={{"cpu",testCpu},{"bus",testMemory},{"i8255",testPpi},{"keyboard",testKeyboard},
            {"i8257",testDma},{"i8275",testCrt},{"formats",testFormats},{"snapshot",testState},{"debug",testDebug},{"assembler",testAssembler},{"video",testVideo}};
        if(auto it=tests.find(argv[1]);it!=tests.end()) it->second();
        else {
            if(argc<3) return 2;
            fs::path home=argv[2];
            if(!fs::exists(home/"rom"/(std::string(argv[1])=="monitor16"?"mon16.bin":"mon32.bin")) ||
               !fs::exists(home/"rom"/"font.bin") ||
               (std::string(argv[1]).find('.')!=std::string::npos && !fs::exists(home/"games"/argv[1]))) {
                std::cout<<"External media not installed\n";return 77;
            }
            integration(argv[1],home);
        }
        std::cout<<argv[1]<<" PASS\n";return 0;
    } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
