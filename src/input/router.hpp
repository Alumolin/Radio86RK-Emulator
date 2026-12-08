#pragma once
#include "keymap.hpp"
#include <map>

namespace rk::keys {
// Owners describe held controls. Only the Keyboard connected to the bus
// contains the resulting electrical contact state. The UI reads that device.
class Router {
    struct Held {int key,ss;unsigned consumed=0;};
    std::map<unsigned,Held> owners;
    std::array<bool,67> restored{};
    static constexpr unsigned mouseOwner=0x300, stickyOwner=0x310;
    void drive(Keyboard& k) const {
        bool translate=false, synthetic=false;
        unsigned consumed=0;
        for(auto [token,h]:owners) {
            consumed|=h.consumed;
            if(h.ss>=0){translate=true;synthetic|=bool(h.ss);}
        }
        k.release();
        for(int i=0;i<67;++i) if(restored[i]) k.key(i,true);
        for(auto [token,h]:owners) {
            if(h.key<0 || h.key>=67) continue;
            if(token<mouseOwner && (unsigned(modifier(token))&consumed)) continue;
            if(h.key==shift && token<mouseOwner && translate) continue;
            k.key(h.key,true);
        }
        if(synthetic) k.key(shift,true);
    }
public:
    struct Event {int key=-1;bool fresh=false;};
    unsigned mods() const {
        unsigned bits=0;
        for(auto [token,h]:owners) if(token<512) bits|=modifier(token);
        return bits;
    }
    void adopt(const Keyboard& k) {
        owners.clear();for(int i=0;i<67;++i) restored[i]=k.pressed(i);
    }
    void clear(Keyboard& k) {owners.clear();restored={};k.release();}
    Event physical(Keyboard& k,const Profile& p,bool rus,unsigned scan,bool down) {
        auto it=owners.find(scan);
        if(!down) {
            if(it==owners.end()) {
                auto mapped=resolve(p.layers[rus],scan,mods());
                if(mapped && mapped->first<67 && restored[mapped->first]) {
                    restored[mapped->first]=false;drive(k);return {mapped->first,true};
                }
                return {};
            }
            int key=it->second.key;owners.erase(it);drive(k);return {key,true};
        }
        if(it!=owners.end()) return {it->second.key,false}; // typematic belongs to the ROM
        auto hit=resolve(p.layers[rus],scan,mods());
        Held h=hit?Held{hit->first,hit->second.ss,hit->second.mods}:Held{-1,-1};
        owners.emplace(scan,h);
        if(h.key>=0 && h.key<67) restored[h.key]=false;
        drive(k);return {h.key,true};
    }
    void pointer(Keyboard& k,int id,bool down,bool latch=false) {
        if(down) {
            if(id<0 || id>=67) return;
            restored[id]=false;
            if(latch && (id==shift || id==control)) {
                unsigned token=stickyOwner+unsigned(id);
                if(owners.contains(token)) owners.erase(token);
                else owners[token]={id,-1};
            } else owners[mouseOwner]={id,-1};
        } else {
            auto it=owners.find(mouseOwner);
            if(it!=owners.end()) {
                bool complete=it->second.key<shift;
                owners.erase(it);
                if(complete) unlatch(k);
            }
        }
        drive(k);
    }
    void unlatch(Keyboard& k) {
        owners.erase(stickyOwner+shift);owners.erase(stickyOwner+control);drive(k);
    }
    void cancelPointer(Keyboard& k) {owners.erase(mouseOwner);unlatch(k);}
};
}
