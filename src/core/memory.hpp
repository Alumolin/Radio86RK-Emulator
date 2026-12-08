#pragma once
#include "types.hpp"
#include <stdexcept>

namespace rk {
struct Firmware {
    std::array<byte,2048> monitor{};
    std::array<byte,1024> glyph{};
};
struct Memory {
    explicit Memory(unsigned kib):kib(kib) {
        if(kib!=16 && kib!=32) throw std::invalid_argument("RAM must be 16 or 32 KiB");
    }
    unsigned kib;
    std::array<byte,32768> ram{};
    bool shadow=true;
    unsigned size() const {return kib*1024;}
    bool writable(unsigned address) const {return address<ram.size() && address<size();}
};
}
