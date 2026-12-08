#pragma once
#include "core/types.hpp"

namespace rk {
// Mode 0 is wired on the RK motherboard. Input pins and output latches are separate.
struct I8255 {
    std::array<byte,3> latch{};
    byte control=0x9b;
    byte driveMask(unsigned port) const {
        if(port==0) return (control&16)?0:255;
        if(port==1) return (control&2)?0:255;
        return byte(((control&8)?0:0xf0)|((control&1)?0:0x0f));
    }
    byte pins(unsigned port,byte external=255) const {
        if(port>2) return 255;
        byte mask=driveMask(port);
        return byte((latch[port]&mask)|(external&~mask));
    }
    void write(unsigned reg,byte value) {
        if(reg<3) {latch[reg]=value;return;}
        if(value&0x80) {control=value;latch={};return;}
        byte bit=byte(1u<<((value>>1)&7));
        if(value&1) latch[2]|=bit; else latch[2]&=~bit;
    }
};
}
