#pragma once
#include "core/types.hpp"
#include <algorithm>

namespace rk {
struct Cell {byte symbol=0, attr=0;};
struct Frame {
    std::array<Cell,128*64> cells{};
    std::array<byte,4> cfg{77,29,0x99,0x93};
    byte cx=255,cy=255;
    bool enabled=false;
    ClockCount number=0;
    int cols() const {return (cfg[0]&127)+1;}
    int rows() const {return (cfg[1]&63)+1;}
    int lines() const {return (cfg[2]&15)+1;}
};

struct I8275 {
    Frame drawing{},front{};
    byte status=0,command=0,param=0,field=0;
    unsigned row=0,phase=0;
    bool stopDma=false,endScreen=false,preset=false;
    byte peek(unsigned reg) const {return reg?status:0;}
    byte read(unsigned reg) {
        if(reg) {byte result=status;status&=0x44;return result;}
        // The RK has no light pen. Its latched coordinates remain zero.
        if(command==3 && param<2) ++param; else status|=8;
        return 0;
    }
    void write(unsigned reg,byte v) {
        if(reg) {
            command=v>>5;param=0;
            if(preset) {row=0;phase=0;preset=false;}
            switch(command) {
            case 0: status=0;row=phase=0;break;
            case 1: status|=0x44;break;
            case 2: status&=~4;break;
            case 5: status|=0x40;break;
            case 6: status&=~0x40;break;
            case 7: preset=true;break;
            }
        } else if(command==0 && param<4) drawing.cfg[param++]=v;
        else if(command==4 && param<2) {if(param++==0) drawing.cx=v;else drawing.cy=v;}
        else status|=8;
    }
    unsigned rowThirds() const {
        unsigned retrace=2*((drawing.cfg[3]&15)+1);
        return 4*(drawing.cols()+retrace)*drawing.lines();
    }
    template<class Fetch> void fetchRow(Fetch&& fetch) {
        byte value=0;
        bool endRow=endScreen;
        unsigned transfers=0;
        // A pathological program can request more DMA than there are bus slots in a row.
        // Signal underflow instead of creating additional, nonexistent bus time.
        unsigned capacity=rowThirds()/12;
        auto next=[&] {
            if(transfers++>=capacity || !fetch(value)) {status|=2;value=0;stopDma=true;}
            return value;
        };
        for(int x=0;x<drawing.cols();++x) {
            Cell& cell=drawing.cells[row*128+x];
            cell={};
            if(stopDma || !(status&4)) continue;
            byte ch=next();
            if(ch>=0xf0 && ch<=0xf3) {
                endRow=true;endScreen|=ch>=0xf2;
                if(ch&1) {
                    if(x+1<drawing.cols()) next();
                    stopDma=endScreen;
                    while(++x<drawing.cols()) drawing.cells[row*128+x]={};
                    break;
                }
            }
            if(endRow || ch>=0xf0) continue;
            if((ch&0xc0)==0x80) {
                field=ch&63;
                if(drawing.cfg[3]&64) continue;
                ch=next()&127;
            }
            cell={ch,field};
        }
    }
    template<class Fetch> void tick(unsigned cycles, Fetch&& fetch) {
        if(preset) return;
        // Three character clocks per four CPU T states. Work in thirds of a T state.
        unsigned period=rowThirds();
        phase+=cycles*3;
        while(phase>=period) {
            phase-=period;
            if(row==0) {field=0;stopDma=endScreen=false;}
            if(row<unsigned(drawing.rows())) fetchRow(fetch);
            if(row+1==unsigned(drawing.rows())) {
                if(status&0x40) status|=0x20;
                drawing.enabled=status&4; ++drawing.number;
                front=drawing; // Only completed frames cross the device/UI boundary.
            }
            if(++row>=unsigned(drawing.rows()+1+(drawing.cfg[1]>>6))) row=0;
        }
    }
};
}
