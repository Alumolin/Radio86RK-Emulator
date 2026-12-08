#pragma once
#include "types.hpp"

namespace rk {

// Register numbering follows the three-bit fields in the instruction encoding.
template<class Bus> struct Cpu {
    Bus &bus;
    byte r[8]{}; // B,C,D,E,H,L,(HL),A
    byte f=2;
    word pc=0, sp=0;
    bool halted=false, interrupts=false;
    unsigned enableDelay=0;
    enum { Carry=1, Parity=4, Aux=16, Zero=64, Sign=128 };
    word pair(int p) const { return p==3 ? sp : word(r[p*2]*256+r[p*2+1]); }
    void pair(int p,word v) {
        if(p==3) sp=v;
        else { r[p*2]=v>>8; r[p*2+1]=byte(v); }
    }
    byte reg(int i) { return i==6 ? bus.read(pair(2)) : r[i]; }
    void reg(int i,byte v) { if(i==6) bus.write(pair(2),v); else r[i]=v; }
    byte fetch() { return bus.read(pc++); }
    word immediate() { byte lo=fetch(); return word(lo+256*fetch()); }
    void push(word v) { bus.write(--sp,v>>8); bus.write(--sp,byte(v)); }
    word pop() { byte lo=bus.read(sp++); return word(lo+256*bus.read(sp++)); }
    static byte flags(byte v) {
        byte fold=v^(v>>4); fold^=fold>>2; fold^=fold>>1;
        return 2|(v&Sign)|(v==0?Zero:0)|((fold&1)?0:Parity);
    }
    bool condition(int i) const {
        constexpr byte mask[]={Zero,Carry,Parity,Sign};
        return bool(f&mask[i/2])==bool(i&1);
    }
    void alu(int op,byte v) {
        auto &a=r[7]; unsigned c=(op==1 || op==3) && (f&Carry);
        if(op<=1) {
            unsigned sum=a+v+c;
            f=flags(byte(sum))|(sum>255?Carry:0)|(((a&15)+(v&15)+c>15)?Aux:0);
            a=byte(sum);
        } else if(op==2 || op==3 || op==7) {
            byte diff=byte(a-v-c);
            f=flags(diff)|(a<v+c?Carry:0)|((a&15)>=(v&15)+c?Aux:0);
            if(op!=7) a=diff;
        } else {
            byte ac=(op==4 && ((a|v)&8))?Aux:0;
            if(op==4) a&=v;
            if(op==5) a^=v;
            if(op==6) a|=v;
            f=flags(a)|ac;
        }
    }
    void reset() {
        pc=0; halted=false; interrupts=false; enableDelay=0;
    }
    int step() {
        if(halted) return 4;
        const byte op=fetch();
        const int cycles=execute(op);
        if(enableDelay && --enableDelay==0) interrupts=true;
        return cycles;
    }
    // During INTA the interrupting device supplies an opcode instead of a ROM fetch.
    // All restart vectors are single-byte instructions; the base RK has no IRQ source.
    int interrupt(byte opcode) {
        if(!interrupts || enableDelay) return 0;
        halted=false; interrupts=false;
        return execute(opcode);
    }
private:
    int execute(byte op) {
        int dst=(op>>3)&7, src=op&7, p=dst/2;
        auto &a=r[7];
        if(op>=0x40 && op<0x80) {
            if(op==0x76) { halted=true; return 7; }
            reg(dst,reg(src)); return dst==6 || src==6 ? 7:5;
        }
        if(op>=0x80 && op<0xc0) { alu(dst,reg(src)); return src==6?7:4; }
        if(op<0x40) {
            if(src==4 || src==5) {
                byte old=reg(dst), v=byte(old+(src==4?1:-1));
                bool ac=src==4 ? (old&15)==15 : (old&15)!=0;
                f=flags(v)|(f&Carry)|(ac?Aux:0); reg(dst,v);
                return dst==6?10:5;
            }
            if(src==6) { reg(dst,fetch()); return dst==6?10:7; }
            if(src==1) {
                if(!(dst&1)) { pair(p,immediate()); return 10; }
                unsigned sum=unsigned(pair(2))+pair(p);
                pair(2,word(sum)); f=(f&~Carry)|(sum>>16); return 10;
            }
            if(src==3) { pair(p,word(pair(p)+((dst&1)?-1:1))); return 5; }
            if(src==0) return 4;
        } else {
            switch(src) {
            case 0: if(condition(dst)) { pc=pop(); return 11; } return 5;
            case 2: { word addr=immediate(); if(condition(dst)) pc=addr; return 10; }
            case 4: { word addr=immediate(); if(condition(dst)) { push(pc); pc=addr; return 17; } return 11; }
            case 6: alu(dst,fetch()); return 7;
            case 7: push(pc); pc=dst*8; return 11;
            case 1: if(!(dst&1)) {
                word v=pop();
                if(p==3) { a=v>>8; f=(v&0xd5)|2; } else pair(p,v);
                return 10;
            } break;
            case 5: if(!(dst&1)) {
                push(p==3?word(a*256+f):pair(p)); return 11;
            } else { word addr=immediate(); push(pc); pc=addr; return 17; }
            }
        }
        byte carry=0;
        switch(op) {
        case 0x02: case 0x12: bus.write(pair(p),a); return 7;
        case 0x0a: case 0x1a: a=bus.read(pair(p)); return 7;
        case 0x07: carry=a>>7; a=byte(a*2+carry); break;
        case 0x0f: carry=a&1; a=byte((a>>1)+128*carry); break;
        case 0x17: carry=a>>7; a=byte(a*2+(f&Carry)); break;
        case 0x1f: carry=a&1; a=byte((a>>1)+128*(f&Carry)); break;
        case 0x22: { word addr=immediate(); bus.write(addr,r[5]); bus.write(word(addr+1),r[4]); return 16; }
        case 0x2a: { word addr=immediate(); r[5]=bus.read(addr); r[4]=bus.read(word(addr+1)); return 16; }
        case 0x27: {
            bool hi=a>0x99 || (f&Carry);
            byte fix=((a&15)>9 || (f&Aux)?6:0)+(hi?0x60:0);
            alu(0,fix); f=(f&~Carry)|byte(hi); return 4;
        }
        case 0x2f: a=~a; return 4;
        case 0x32: bus.write(immediate(),a); return 13;
        case 0x3a: a=bus.read(immediate()); return 13;
        case 0x37: f|=Carry; return 4;
        case 0x3f: f^=Carry; return 4;
        case 0xc3: case 0xcb: pc=immediate(); return 10;
        case 0xc9: case 0xd9: pc=pop(); return 10;
        case 0xd3: bus.out(fetch(),a); return 10;
        case 0xdb: a=bus.in(fetch()); return 10;
        case 0xe3: { word old=pair(2); pair(2,pop()); push(old); return 18; }
        case 0xe9: pc=pair(2); return 5;
        case 0xeb: { word old=pair(1); pair(1,pair(2)); pair(2,old); return 4; }
        case 0xf3: interrupts=false; enableDelay=0; return 4;
        case 0xf9: sp=pair(2); return 5;
        case 0xfb: enableDelay=2; return 4;
        default: return 4;
        }
        f=(f&~Carry)|carry; return 4;
    }
};
}
