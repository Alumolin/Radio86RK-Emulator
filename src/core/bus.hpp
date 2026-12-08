#pragma once
#include "memory.hpp"
#include "devices/i8255.hpp"
#include "devices/i8257.hpp"
#include "devices/i8275.hpp"
#include "devices/keyboard.hpp"
#include "devices/cassette.hpp"

namespace rk {
struct Watch {
    bool enabled=false,reads=true,writes=true,hit=false;
    word first=0,last=0,where=0;
    void access(word address,bool write) {
        if(enabled && (write?writes:reads) && address>=first && address<=last) {hit=true;where=address;}
    }
};
struct Bus {
    Bus(const Firmware& rom,unsigned kib):firmware(rom),memory(kib) {}
    Firmware firmware;
    Memory memory;
    I8255 ppi,expansion;
    I8257 dma;
    I8275 crt;
    Keyboard keyboard;
    Cassette deck;
    Watch watch;
    bool rusLamp() const { return (ppi.driveMask(2)&ppi.latch[2]&8)!=0; }
    byte port(unsigned reg) const {
        if(reg==1) return ppi.pins(1,keyboard.columns(ppi.pins(0)));
        if(reg==2) {
            byte ext=byte((0xe0&~keyboard.modifiers)|(deck.input()?16:0)|15);
            return ppi.pins(2,ext);
        }
        return ppi.pins(reg);
    }
    // Debug inspection does not acknowledge IRQ/clear status or switch the reset overlay.
    byte peek(word a) const {
        if(a>=0xf000 || (memory.shadow && a<0x1000)) return firmware.monitor[a&2047];
        if(memory.writable(a)) return memory.ram[a];
        switch(a>>13) {
        case 4:return port(a&3);
        case 5:return expansion.pins(a&3);
        case 6:return crt.peek(a&1);
        default:return 255;
        }
    }
    byte read(word a) {
        watch.access(a,false);
        if(a>=0xf000) memory.shadow=false;
        if((a>>13)==6) return crt.read(a&1);
        return peek(a);
    }
    void write(word a,byte v) {
        watch.access(a,true);
        if(memory.writable(a)) {memory.ram[a]=v;return;}
        switch(a>>13) {
        case 4:ppi.write(a&3,v);break;
        case 5:expansion.write(a&3,v);break;
        case 6:crt.write(a&1,v);break;
        case 7:dma.write(a&15,v);break;
        }
    }
    byte in(byte port){return read(word(port*257));}
    void out(byte port,byte v){write(word(port*257),v);}
};
}
