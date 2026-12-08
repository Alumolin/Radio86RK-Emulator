#pragma once
#include "core/memory.hpp"
#include <filesystem>
#include <fstream>
#include <vector>
#include <span>
#include <algorithm>

namespace rk {
using Bytes=std::vector<byte>;
namespace fs=std::filesystem;
inline Bytes readFile(const fs::path& file,size_t maximum=32*1024*1024+4096) {
    std::ifstream input(file,std::ios::binary|std::ios::ate);
    if(!input) throw std::runtime_error("Cannot open file");
    auto length=input.tellg();
    if(length<=0 || static_cast<uint64_t>(length)>maximum) throw std::runtime_error("Invalid file size");
    Bytes bytes(static_cast<size_t>(length));input.seekg(0);
    if(!input.read(reinterpret_cast<char*>(bytes.data()),length)) throw std::runtime_error("File read failed");
    return bytes;
}
inline uint32_t crc32(std::span<const byte> bytes) {
    static constexpr auto table=[] {
        std::array<uint32_t,256> result{};
        for(unsigned i=0;i<256;++i) {
            uint32_t v=i;
            for(int j=0;j<8;++j) v=(v>>1)^((v&1)?0xedb88320u:0);
            result[i]=v;
        }
        return result;
    }();
    uint32_t crc=~0u;
    for(byte b:bytes) crc=table[(crc^b)&255]^(crc>>8);
    return ~crc;
}
inline Firmware loadFirmware(const fs::path& romDir,unsigned kib) {
    auto mon=readFile(romDir/(kib==16?"mon16.bin":"mon32.bin"),2048);
    auto font=readFile(romDir/"font.bin",2048);
    if(mon.size()!=2048 || (font.size()!=1024 && font.size()!=2048))
        throw std::runtime_error("Monitor ROM must be 2048 bytes; font must be 1024 or 2048 bytes");
    Firmware f;
    std::copy(mon.begin(),mon.end(),f.monitor.begin());
    std::copy_n(font.begin(),1024,f.glyph.begin());
    return f;
}
}
