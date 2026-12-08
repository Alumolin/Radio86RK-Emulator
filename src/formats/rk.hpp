#pragma once
#include "core/types.hpp"
#include <vector>
#include <stdexcept>
#include <algorithm>
namespace rk {
struct Tape {
    word start;
    std::vector<byte> data;
    word checksum() const {
        byte lo=0,hi=0;
        for(size_t i=0;i<data.size();++i) {
            unsigned sum=lo+data[i]; lo=byte(sum);
            if(i+1<data.size()) hi=byte(hi+data[i]+(sum>>8));
        }
        return word(hi*256+lo);
    }
    std::vector<byte> stream() const {
        word end=word(start+data.size()-1), sum=checksum();
        std::vector<byte> out{0xe6,byte(start>>8),byte(start),byte(end>>8),byte(end)};
        out.reserve(data.size()+10);
        out.insert(out.end(),data.begin(),data.end());
        out.insert(out.end(),{0,0,0xe6,byte(sum>>8),byte(sum)});
        return out;
    }
    static Tape parse(const std::vector<byte>& raw) {
        try {return parseAt(raw,0);}
        catch(const std::runtime_error&) {
            auto sync=std::find_if(raw.begin(),raw.end(),[](byte b){return b!=0;});
            if(sync==raw.end() || *sync!=0xe6) throw;
            return parseAt(raw,size_t(sync-raw.begin())+1);
        }
    }
private:
    static Tape parseAt(const std::vector<byte>& raw,size_t i) {
        if(raw.size()-i<5) throw std::runtime_error("header");
        word start=word(raw[i]*256+raw[i+1]), end=word(raw[i+2]*256+raw[i+3]);
        i+=4;
        if(end<start || end>=0x8000 || raw.size()-i<size_t(end-start+1))
            throw std::runtime_error("range");
        size_t tail=i+end-start+1;
        Tape t{start,{raw.begin()+i,raw.begin()+tail}};
        if(tail==raw.size()) return t;
        size_t last=raw.size()-2;
        if(last!=tail && (last<tail+1 || raw[last-1]!=0xe6 ||
           !std::all_of(raw.begin()+tail,raw.begin()+last-1,[](byte b){return !b;})))
            throw std::runtime_error("trailer");
        if(t.checksum()!=raw[last]*256+raw[last+1]) throw std::runtime_error("checksum");
        return t;
    }
};
}
