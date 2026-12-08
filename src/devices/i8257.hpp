#pragma once
#include "core/types.hpp"

namespace rk {
struct I8257 {
    struct Channel {word address=0,count=0;}; // count[15:14] holds the transfer type
    std::array<Channel,4> channels{};
    byte mode=0,status=0;
    bool msb=false;
    void write(byte reg,byte v) {
        if(reg==8) {mode=v;return;}
        if(reg>=8) return;
        unsigned ch=reg/2;
        auto writeHalf=[&](Channel& c) {
            word& dst=(reg&1)?c.count:c.address;
            dst=msb?word((dst&0xff)|(v<<8)):word((dst&0xff00)|v);
        };
        writeHalf(channels[ch]);
        if(ch==2 && (mode&128)) writeHalf(channels[3]);
        msb=!msb;
    }
    byte read(byte reg) {
        if(reg==8) {byte old=status;status&=0xf0;return old;}
        if(reg>=8) return 255;
        auto c=channels[reg/2];
        word value=(reg&1)?c.count:c.address;
        byte half=msb?byte(value>>8):byte(value);
        msb=!msb;
        return half;
    }
    // On the RK, only DREQ2 / DACK2 are connected to the display.
    bool acknowledge(unsigned ch,word& address) {
        if(ch>=4 || !(mode&(1u<<ch))) return false;
        auto &c=channels[ch];
        address=c.address;
        bool terminal=(c.count&0x3fff)==0;
        c.address++;
        c.count=word((c.count&0xc000)|((c.count-1)&0x3fff));
        if(terminal) {
            status|=byte(1u<<ch);
            if(ch==2 && (mode&128)) c=channels[3];
            else if(mode&64) mode&=byte(~(1u<<ch));
        }
        return true;
    }
};
}
