#pragma once
#include "core/machine.hpp"
#include "files.hpp"
#include <memory>
#include <type_traits>

namespace rk::state {
constexpr size_t maxBytes=2*Cassette::maxSamples+262144;
struct Writer {
    Bytes data;
    template<class T> void value(const T& x) {
        if constexpr(std::is_same_v<T,bool>) data.push_back(x?1:0);
        else for(unsigned s=0;s<8*sizeof(T);s+=8) data.push_back(byte(x>>s));
    }
    template<class R> void bytes(const R& r) {data.insert(data.end(),r.begin(),r.end());}
    void block(const Bytes& b) {value(uint32_t(b.size()));bytes(b);}
};
struct Reader {
    std::span<const byte> data;
    size_t pos=0;
    void need(size_t n) const {if(n>data.size()-pos) throw std::runtime_error("Truncated snapshot");}
    template<class T> void value(T& x) {
        need(sizeof(T));
        if constexpr(std::is_same_v<T,bool>) {
            if(data[pos]>1) throw std::runtime_error("Invalid Boolean in snapshot");
            x=data[pos++]!=0;
        } else {
            uint64_t v=0;
            for(unsigned s=0;s<8*sizeof(T);s+=8) v|=uint64_t(data[pos++])<<s;
            x=static_cast<T>(v);
        }
    }
    template<class R> void bytes(R& r) {need(r.size());std::copy_n(data.begin()+pos,r.size(),r.begin());pos+=r.size();}
    void block(Bytes& b) {
        uint32_t n;value(n);need(n);
        if(n>Cassette::maxSamples) throw std::runtime_error("Invalid tape size in snapshot");
        b.resize(n);bytes(b);
    }
};
template<class A,class... T> void fields(A& archive,T&... v) {(archive.value(v),...);}
template<class A,class F> void frame(A& a,F& f) {
    a.bytes(f.cfg);fields(a,f.cx,f.cy,f.enabled,f.number);
    for(auto &c:f.cells) fields(a,c.symbol,c.attr);
}
template<class A,class M> void machine(A& a,M& m) {
    auto &b=m.bus;auto &cpu=m.cpu;
    a.bytes(b.memory.ram);a.value(b.memory.shadow);
    for(auto& reg:cpu.r) a.value(reg);
    fields(a,cpu.pc,cpu.sp,cpu.f,cpu.interrupts,cpu.halted,cpu.enableDelay,
           m.instructions,m.cpuTicks,m.dmaTicks);
    a.bytes(b.keyboard.rows);a.value(b.keyboard.modifiers);
    for(auto* p:{&b.ppi,&b.expansion}) {a.value(p->control);a.bytes(p->latch);}
    fields(a,b.dma.mode,b.dma.status,b.dma.msb);
    for(auto &ch:b.dma.channels) fields(a,ch.address,ch.count);
    auto &v=b.crt;
    fields(a,v.status,v.command,v.param,v.field,v.row,v.phase,v.stopDma,v.endScreen,v.preset);
    frame(a,v.drawing);frame(a,v.front);
    auto &d=b.deck;
    fields(a,d.mode,d.position,d.phase,d.full);a.block(d.medium);a.block(d.recorded);
}
constexpr std::array<byte,8> signature{'R','K','8','6','S','T',1,0};
inline Bytes save(const Machine& m) {
    Writer w;w.bytes(signature);w.value(byte(m.bus.memory.kib));
    w.value(crc32(m.bus.firmware.monitor));w.value(crc32(m.bus.firmware.glyph));
    machine(w,m);
    w.value(crc32(w.data));
    return std::move(w.data);
}
inline unsigned ramSize(std::span<const byte> src) {
    if(src.size()<21 || src.size()>maxBytes || !std::equal(signature.begin(),signature.end(),src.begin()) ||
       (src[8]!=16 && src[8]!=32)) throw std::runtime_error("Unknown or corrupt RK86 snapshot");
    return src[8];
}
inline std::unique_ptr<Machine> restore(std::span<const byte> src,const Firmware& rom) {
    unsigned kib=ramSize(src);
    Reader tail{src.last(4)};uint32_t expected;tail.value(expected);
    auto payload=src.first(src.size()-4);
    if(expected!=crc32(payload)) throw std::runtime_error("Snapshot checksum mismatch");
    Reader r{payload,9};
    uint32_t monitorId,fontId;fields(r,monitorId,fontId);
    if(monitorId!=crc32(rom.monitor) || fontId!=crc32(rom.glyph)) throw std::runtime_error("Different monitor or font ROM");
    auto m=std::make_unique<Machine>(rom,kib);
    machine(r,*m);
    auto &c=m->bus.crt;auto &d=m->bus.deck;
    if(r.pos!=payload.size() || m->cpu.enableDelay>2 || (m->cpu.f&0x2a)!=2 ||
       c.row>=68 || c.phase>100000 || c.command>7 || c.param>4 || d.mode>Cassette::Record ||
       d.position>d.medium.size() || d.phase>=clockHz)
        throw std::runtime_error("Invalid device state");
    return m;
}
}
