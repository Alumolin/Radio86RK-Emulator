#pragma once
#include "core/machine.hpp"
#include <set>
#include <string>
#include <optional>
#include <charconv>

namespace rk {
inline std::string hex(unsigned v,int digits=4) {
    constexpr char lut[]="0123456789ABCDEF";std::string result(digits,'0');
    for(int i=digits-1;i>=0;--i) {result[i]=lut[v&15];v>>=4;}
    return result;
}
inline unsigned fromHex(std::string_view text,unsigned maximum=65535) {
    unsigned v=0;
    auto r=std::from_chars(text.data(),text.data()+text.size(),v,16);
    if(text.empty() || r.ec!=std::errc{} || r.ptr!=text.data()+text.size() || v>maximum)
        throw std::runtime_error("Invalid hexadecimal value");
    return v;
}
struct Instruction {std::string text;int bytes=1;bool call=false;};
inline Instruction decode(byte op,byte lo=0,byte hi=0) {
    const std::string n=hex(lo,2)+"H",nn=hex(hi*256+lo)+"H";
    static const std::string regs[]{"B","C","D","E","H","L","M","A"};
    static const std::string pairs[]{"B","D","H","SP"};
    static const std::string alu[]{"ADD","ADC","SUB","SBB","ANA","XRA","ORA","CMP"};
    static const std::string imm[]{"ADI","ACI","SUI","SBI","ANI","XRI","ORI","CPI"};
    static const std::string cond[]{"NZ","Z","NC","C","PO","PE","P","M"};
    int d=(op>>3)&7,s=op&7,p=d/2;
    if(op<0x40) {
        switch(s) {
        case 0:return {"NOP"};
        case 1:return (d&1)?Instruction{"DAD "+pairs[p]}:Instruction{"LXI "+pairs[p]+","+nn,3};
        case 3:return {((d&1)?"DCX ":"INX ")+pairs[p]};
        case 4:return {"INR "+regs[d]};
        case 5:return {"DCR "+regs[d]};
        case 6:return {"MVI "+regs[d]+","+n,2};
        case 7:{static const char* list[]={"RLC","RRC","RAL","RAR","DAA","CMA","STC","CMC"};return {list[d]};}
        }
        if(p<2) return {((d&1)?"LDAX ":"STAX ")+pairs[p]};
        static const std::string dir[]={"SHLD ","LHLD ","STA ","LDA "};
        return {dir[d-4]+nn,3};
    }
    if(op<0x80) return op==0x76?Instruction{"HLT"}:Instruction{"MOV "+regs[d]+","+regs[s]};
    if(op<0xc0) return {alu[d]+" "+regs[s]};
    switch(s) {
    case 0:return {"R"+cond[d]};
    case 1:if(!(d&1)) return {"POP "+(p==3?"PSW":pairs[p])};
           if(p<2) return {"RET"};
           return {p==2?"PCHL":"SPHL"};
    case 2:return {"J"+cond[d]+" "+nn,3};
    case 3:switch(d) {
           case 0:case 1:return {"JMP "+nn,3};
           case 2:return {"OUT "+n,2};
           case 3:return {"IN "+n,2};
           case 4:return {"XTHL"};case 5:return {"XCHG"};
           case 6:return {"DI"};default:return {"EI"};
           }
    case 4:return {"C"+cond[d]+" "+nn,3,true};
    case 5:if(d&1) return {"CALL "+nn,3,true};
           return {"PUSH "+(p==3?"PSW":pairs[p])};
    case 6:return {imm[d]+" "+n,2};
    default:return {"RST "+std::to_string(d),1,true};
    }
}
inline Instruction at(const Bus& b,word pc) {
    return decode(b.peek(pc),b.peek(word(pc+1)),b.peek(word(pc+2)));
}
struct Debugger {
    std::set<word> points;
    std::optional<word> skip;
    struct Return {word pc,sp;};
    std::optional<Return> until;
    bool paused=false;
    void resume(Machine& m) {paused=false;until.reset();skip=m.cpu.pc;m.bus.watch.hit=false;}
    void step(Machine& m) {
        paused=true;until.reset();skip.reset();m.bus.watch.hit=false;m.step();
    }
    void over(Machine& m) {
        auto ins=at(m.bus,m.cpu.pc);
        if(!ins.call) {step(m);return;}
        resume(m);until=Return{word(m.cpu.pc+ins.bytes),m.cpu.sp};
    }
    int next(Machine& m) {
        if(paused) return 0;
        auto pc=m.cpu.pc;
        bool stop=(!skip || *skip!=pc) && points.contains(pc);
        stop|=until && pc==until->pc && m.cpu.sp==until->sp;
        skip.reset();
        if(stop) {paused=true;until.reset();return 0;}
        int cost=m.step();
        if(m.bus.watch.hit) {paused=true;until.reset();}
        return cost;
    }
};
}
