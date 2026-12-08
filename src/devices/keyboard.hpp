#pragma once
#include "core/types.hpp"

namespace rk {
// A low output on any PA line selects the corresponding row. PB inputs have pull-ups.
struct Keyboard {
    std::array<byte,8> rows{};
    byte modifiers=0;
    bool pressed(unsigned id) const {
        if(id<64) return (rows[id/8] & (1u<<(id%8)))!=0;
        return id<67 && (modifiers & (32u<<(id-64)))!=0;
    }
    void key(unsigned position,bool pressed) {
        if(position>=67) return;
        byte& row=position<64 ? rows[position/8] : modifiers;
        byte mask=byte(1u<<(position<64 ? position%8 : position-59));
        if(pressed) row|=mask; else row&=~mask;
    }
    void release() {rows={};modifiers=0;}
    byte columns(byte select) const {
        // Diodes isolate PA drivers, not individual switches. A floating row
        // connected through two closed switches can pull another PB line low.
        byte low=0, previous;
        do {
            previous=low;
            for(unsigned i=0;i<rows.size();++i)
                if(!(select&(1u<<i)) || (low&rows[i])) low|=rows[i];
        } while(low!=previous);
        return byte(~low);
    }
};
}
