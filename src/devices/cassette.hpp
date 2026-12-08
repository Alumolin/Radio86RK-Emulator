#pragma once
#include "core/types.hpp"
#include "formats/rk.hpp"
#include <stdexcept>
#include <vector>

namespace rk {
// The deck presents only the signal at PC4 and samples only the output pin PC0.
// It never consults the instruction pointer, RAM or the ROM entry-point table.
struct Cassette {
    enum Mode:byte { Stop, Play, Record };
    Mode mode=Stop;
    static constexpr unsigned rate=22050, maxSamples=32*1024*1024;
    std::vector<byte> medium, recorded;
    unsigned position=0, phase=0;
    bool full=false;
    bool input() const {return mode==Play && position<medium.size() && medium[position]>=128;}
    void mount(std::vector<byte> pcm) {
        if(pcm.size()>maxSamples) throw std::runtime_error("Cassette too long");
        medium=std::move(pcm);position=phase=0;mode=Stop;
    }
    void mountBlock(const Tape& tape) {
        // Manchester: inverted bit in the first half, data bit in the second.
        // At 1200 bit/s the ROM samples PC4 after the mid-bit transition.
        auto block=tape.stream();
        block.insert(block.begin(),256,0);
        std::vector<byte> pcm;
        pcm.reserve((block.size()+1)*148);
        unsigned phaseHalf=0;
        for(byte v:block) for(int b=7;b>=0;--b) for(int half=0;half<2;++half) {
            bool level=((v>>b)&1)^(half==0);
            phaseHalf+=rate;
            unsigned samples=phaseHalf/2400; phaseHalf%=2400;
            pcm.insert(pcm.end(),samples,level?224:32);
        }
        pcm.insert(pcm.end(),rate/10,128);
        mount(std::move(pcm));
    }
    void rewind() {mode=Stop;position=phase=0;}
    void play() {if(position<medium.size()) mode=Play;}
    void record() {mode=Record;recorded.clear();phase=0;full=false;}
    void tick(unsigned cycles,bool output) {
        if(mode==Stop) return;
        const uint64_t total=phase+uint64_t(cycles)*rate;
        phase=unsigned(total%clockHz);
        for(uint64_t samples=total/clockHz;samples>0;--samples) {
            if(mode==Record) {
                if(recorded.size()==maxSamples) {mode=Stop;full=true;break;}
                recorded.push_back(output?224:32);
            } else if(++position>=medium.size()) {mode=Stop;break;}
        }
    }
};
}
