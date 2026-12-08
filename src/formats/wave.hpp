#pragma once
#include "files.hpp"
#include "devices/cassette.hpp"
#include <string_view>
#include <optional>

namespace rk {
inline Bytes pcmWave(std::span<const byte> samples) {
    if(samples.empty()) throw std::runtime_error("No recording");
    Bytes out;
    auto tag=[&](std::string_view s){out.insert(out.end(),s.begin(),s.end());};
    auto le=[&](unsigned v,unsigned len){for(unsigned i=0;i<len;++i) out.push_back(byte(v>>(8*i)));};
    size_t pad=samples.size()&1;
    tag("RIFF");le(unsigned(36+samples.size()+pad),4);tag("WAVEfmt ");le(16,4);
    le(1,2);le(1,2);le(Cassette::rate,4);le(Cassette::rate,4);le(1,2);le(8,2);
    tag("data");le(unsigned(samples.size()),4);out.insert(out.end(),samples.begin(),samples.end());
    if(pad) out.push_back(0);
    return out;
}
inline Bytes wavePcm(std::span<const byte> file) {
    auto tag=[&](size_t p,std::string_view s) {
        return p<=file.size() && file.size()-p>=s.size() && std::equal(s.begin(),s.end(),file.begin()+p);
    };
    auto le=[&](size_t p,unsigned n) {
        uint32_t v=0;for(unsigned i=0;i<n;++i) v|=uint32_t(file[p+i])<<(8*i);return v;
    };
    if(!tag(0,"RIFF") || !tag(8,"WAVE") || uint64_t(le(4,4))+8>file.size()) throw std::runtime_error("Invalid RIFF/WAVE");
    unsigned channels=0,rate=0,bits=0,align=0;
    std::span<const byte> data;
    size_t end=size_t(le(4,4))+8;
    for(size_t p=12;p+8<=end;) {
        size_t n=le(p+4,4),body=p+8;
        if(n>end-body) throw std::runtime_error("Truncated WAV chunk");
        if(tag(p,"fmt ")) {
            if(n<16 || le(body,2)!=1) throw std::runtime_error("WAV must use PCM");
            channels=le(body+2,2);rate=le(body+4,4);align=le(body+12,2);bits=le(body+14,2);
        } else if(tag(p,"data")) data=file.subspan(body,n);
        p=body+n+(n&1);
    }
    if((channels!=1 && channels!=2) || (bits!=8 && bits!=16) || align!=channels*bits/8 ||
       rate<8000 || rate>192000 || data.empty() || data.size()%align)
        throw std::runtime_error("Expected 8/16-bit mono/stereo PCM, 8..192 kHz");
    const size_t frames=data.size()/align;
    const uint64_t length=uint64_t(frames)*Cassette::rate/rate;
    if(length==0 || length>Cassette::maxSamples) throw std::runtime_error("Invalid WAV length");
    Bytes pcm(static_cast<size_t>(length));
    for(size_t i=0;i<pcm.size();++i) {
        size_t p=(uint64_t(i)*rate/Cassette::rate)*align;
        unsigned total=0;
        for(unsigned c=0;c<channels;++c,p+=bits/8) total+=bits==8?data[p]:(data[p+1]^128);
        pcm[i]=byte(total/channels);
    }
    return pcm;
}

// Recover a standard MONITOR block from the two-phase PC0 recording. Examine both
// phase alignments and both polarities; only a valid address range and RK checksum are accepted.
inline Tape decodeRecording(std::span<const byte> pcm) {
    if(pcm.size()<100) throw std::runtime_error("No cassette block");
    std::vector<byte> halves;
    halves.reserve(pcm.size()/8);
    auto tryBlock=[&]() -> std::optional<Tape> {
        if(halves.size()<16*8) return {};
        for(unsigned phase=0;phase<2;++phase) {
            std::vector<byte> bits;
            for(size_t i=phase;i+1<halves.size();i+=2) bits.push_back(halves[i+1]);
            for(unsigned offset=0;offset<8;++offset) {
                Bytes bytes;
                for(size_t i=offset;i+8<=bits.size();i+=8) {
                    byte v=0;for(unsigned bit=0;bit<8;++bit) v=byte(v*2+bits[i+bit]);bytes.push_back(v);
                }
                for(int invert=0;invert<2;++invert) {
                    if(invert) for(auto& b:bytes) b^=255;
                    // A genuine sync follows the zero leader (allow a shortened leader).
                    for(size_t k=3;k+10<=bytes.size();++k) {
                        if(bytes[k]!=0xe6 || bytes[k-1] || bytes[k-2]) continue;
                        int first=bytes[k+1]*256+bytes[k+2],last=bytes[k+3]*256+bytes[k+4];
                        if(last<first || last>=32768) continue;
                        size_t end=k+5+size_t(last-first+1)+5;
                        if(end>bytes.size()) continue;
                        try {return Tape::parse(Bytes(bytes.begin()+k,bytes.begin()+end));}
                        catch(const std::runtime_error&){}
                    }
                }
            }
        }
        return {};
    };
    size_t begin=0;
    for(size_t i=1;i<=pcm.size();++i) {
        if(i<pcm.size() && (pcm[i]>=128)==(pcm[begin]>=128)) continue;
        size_t count=i-begin;
        // A half-cell from the standard ROM is ~9.5 samples. Long silence divides blocks.
        if(count>36) {
            if(!halves.empty()) {
                halves.push_back(byte(pcm[begin]>=128));halves.push_back(byte(pcm[begin]>=128));
                if(auto block=tryBlock()) return *block;
                halves.clear();
            }
            halves.push_back(byte(pcm[begin]>=128));
        } else if(count>=4) {
            halves.insert(halves.end(),count<14?1:2,byte(pcm[begin]>=128));
        }
        begin=i;
    }
    if(auto block=tryBlock()) return *block;
    throw std::runtime_error("No complete RK block with a valid checksum; save WAV to keep the signal");
}
}
