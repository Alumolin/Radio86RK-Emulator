#pragma once
#include "bus.hpp"
#include "cpu.hpp"
#include <cstdio>
#include <span>

namespace rk {
struct Machine {
    Machine(const Firmware& rom,unsigned kib=32):bus(rom,kib),cpu{bus} {
        // Observe RET from the original GETC only when both the jump vector and
        // its routine match. Alternate firmware and direct matrix polling need no hook.
        const std::array<byte,15> code{0xcd,1,0xfe,0xb7,0xca,0x63,0xfe,0xaf,0x32,5,
            byte(kib==16?0x36:0x76),0x3a,9,byte(kib==16?0x36:0x76),0xc9};
        knownGetc=rom.monitor[3]==0xc3 && rom.monitor[4]==0x63 && rom.monitor[5]==0xfe &&
            std::equal(code.begin(),code.end(),rom.monitor.begin()+0x663);
        const std::array<byte,13> scan{0x32,2,0x80,0x3a,6,byte(kib==16?0x36:0x76),
            0xe6,1,0xf6,6,0x32,3,0x80};
        knownLampScan=knownGetc && std::equal(scan.begin(),scan.end(),rom.monitor.begin()+0x681);
    }
    Machine(const Machine&)=delete;
    Machine& operator=(const Machine&)=delete;
    Bus bus;
    Cpu<Bus> cpu;
    ClockCount instructions=0,cpuTicks=0,dmaTicks=0;
    bool knownGetc=false,knownLampScan=false;
    // During these four original ROM instructions PC3 is briefly blanked.
    // Input mapping and both alphabet indicators use the value the ROM will
    // restore. Bus::rusLamp() still exposes the instantaneous pin to diagnostics.
    bool keyboardLayoutRus() const {
        if(knownLampScan && cpu.pc>=0xfe84 && cpu.pc<=0xfe8b && !cpu.halted)
            return (bus.memory.ram[bus.memory.kib==16?0x3606:0x7606]&1)!=0;
        return bus.rusLamp();
    }
    int lastMonitorKey=-1; // Observational only; never used as keyboard input.
    int step() {
        if(cpu.pc==0xfe71 && knownGetc && !cpu.halted) lastMonitorKey=cpu.r[7];
        if(!cpu.halted) ++instructions;
        unsigned cost=cpu.step();
        cpuTicks+=cost;
        unsigned stolen=0;
        auto transfer=[&](byte& v) {
            word addr;
            if(!bus.dma.acknowledge(2,addr)) return false;
            v=bus.peek(addr);stolen+=4;
            return true;
        };
        bus.crt.tick(cost,transfer);
        // DMA occupies the same clock domain as CPU and CRTC. Blank rows allow
        // pending transfers to drain even for configurations saturating active video.
        for(unsigned charged=0;charged<stolen;) {
            unsigned slice=stolen-charged;charged=stolen;
            bus.crt.tick(slice,transfer);
        }
        dmaTicks+=stolen;
        bus.deck.tick(cost+stolen,(bus.ppi.pins(2,0)&1)!=0);
        return int(cost+stolen);
    }
    void run(int clocks) {while(clocks>0) clocks-=step();}
    void boot() {run(clockHz/3);}
    void reset(bool cold=false) {
        lastMonitorKey=-1;
        cpu.reset(); bus.memory.shadow=true;
        if(cold) {bus.memory.ram={};std::fill_n(cpu.r,8,0);cpu.f=2;cpu.sp=0;}
        bus.ppi={};bus.expansion={};bus.dma={};bus.crt={};bus.keyboard.release();bus.watch.hit=false;
    }
    void keyStroke(unsigned pos) {
        bus.keyboard.key(pos,true);run(100000);
        bus.keyboard.key(pos,false);run(100000);
    }
    void load(word start,std::span<const byte> bytes) {
        if(bytes.empty() || size_t(start)+bytes.size()>bus.memory.size()) throw std::runtime_error("Program does not fit RAM");
        std::copy(bytes.begin(),bytes.end(),bus.memory.ram.begin()+start);
    }
    // Quick load is an explicit host operation. Use the same keyboard G command as
    // a person would on the 16K or 32K monitor, without patching monitor work areas.
    void launch(const Tape& program,word entry) {
        if(!bus.memory.writable(entry)) throw std::runtime_error("Entry outside RAM");
        load(program.start,program.data);
        keyStroke(39); // G
        for(int shift=12;shift>=0;shift-=4) {
            unsigned digit=(entry>>shift)&15;
            keyStroke(digit<10?16+digit:33+digit-10);
        }
        keyStroke(10); // VK / Enter
    }
};
}
