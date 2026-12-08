#pragma once
#include "keymap.hpp"
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace rk::keys {
inline constexpr size_t maxProfiles=64,maxBindings=16;
inline bool validName(std::string_view s) {
    return !s.empty() && s.size()<=200 && s.find_first_of("\r\n") == s.npos &&
           std::none_of(s.begin(),s.end(),[](unsigned char c){return c<32;});
}
struct Profiles {
    std::vector<Profile> items;
    size_t selected=0;
    int temporary=-1;
    bool automatic=true;
    Chord toggle{0x46};
    Profiles():items{preset(Mode::Original,"Оригинальная РК"),preset(Mode::Modern,"QWERTY / ЙЦУКЕН"),
                      preset(Mode::Phonetic,"Фонетическая"),preset(Mode::Custom,"Пользовательская"),klad()} {}
    size_t active() const {return temporary<0?selected:size_t(temporary);}
    Profile& current() {return items[active()];}
    const Profile& current() const {return items[active()];}
    bool named(std::string_view name,int except=-1) const {
        for(int i=0;i<int(items.size());++i) if(i!=except && items[i].name==name) return true;
        return false;
    }
    void manual(size_t i) {if(i>=items.size()) throw std::runtime_error("Profile index");temporary=-1;selected=i;}
    void game(std::string file) {
        temporary=-1;
        auto upperAscii=[](std::string s){for(char& c:s) if(c>='a' && c<='z')c-=32;return s;};
        if(!automatic || file.empty())return;
        for(size_t i=0;i<items.size();++i) if(upperAscii(items[i].game)==upperAscii(file)) {temporary=int(i);return;}
    }
    size_t add(Profile p) {
        if(items.size()>=maxProfiles || !validName(p.name) || named(p.name))throw std::runtime_error("Invalid or duplicate profile name");
        items.push_back(std::move(p));manual(items.size()-1);return selected;
    }
    static void write(std::ostream& o,const Profile& p) {
        o<<"profile "<<int(p.mode)<<" "<<std::quoted(p.name)<<" "<<std::quoted(p.game)<<"\n";
        for(int layer=0;layer<2;++layer) for(int k=0;k<count;++k)
            for(auto c:p.layers[layer][k])o<<"key "<<layer<<" "<<k<<" "<<c.scan<<" "<<c.mods<<" "<<c.ss<<"\n";
        o<<"end\n";
    }
    static Profile read(std::istream& in) {
        Profile p;int mode;std::string op;
        if(!(in>>op>>mode>>std::quoted(p.name)>>std::quoted(p.game)) || op!="profile" || mode<0 || mode>3 ||
           !validName(p.name) || (!p.game.empty() && !validName(p.game)))throw std::runtime_error("Invalid profile header");
        p.mode=Mode(mode);
        while(in>>op && op=="key") {
            int layer,id;Chord c;
            if(!(in>>layer>>id>>c.scan>>c.mods>>c.ss) || layer<0 || layer>1 || id<0 || id>=count ||
                !c.scan || c.scan>511 || c.mods>7 || c.ss < -1 || c.ss>1 || p.layers[layer][id].size()>=maxBindings ||
                (reserved(c) && !(id==reset && c.scan==0x58 && !c.mods)))throw std::runtime_error("Invalid key binding");
            auto& l=p.layers[layer];
            for(auto& v:l)for(auto existing:v)if(existing.same(c))throw std::runtime_error("Duplicate key binding");
            l[id].push_back(c);
        }
        if(op!="end")throw std::runtime_error("Profile is incomplete");
        for(auto& layer:p.layers) {
            auto& v=layer[reset];
            if(std::none_of(v.begin(),v.end(),[](Chord c){return c.same({0x58});})) {
                if(v.size()>=maxBindings)throw std::runtime_error("No room for hardware reset shortcut");
                v.push_back({0x58});
            }
        }
        return p;
    }
    std::string save() const {
        std::ostringstream o;o<<"RK86KEYS 1 "<<selected<<" "<<unsigned(automatic)<<" "<<toggle.scan<<" "<<toggle.mods<<"\n";
        for(auto& p:items)write(o,p);return o.str();
    }
    static Profiles load(std::string_view data) {
        if(data.size()>4*1024*1024)throw std::runtime_error("Keyboard settings too large");
        std::istringstream in{std::string(data)};Profiles result;result.items.clear();
        std::string sig;int ver,autoFlag;
        if(!(in>>sig>>ver>>result.selected>>autoFlag>>result.toggle.scan>>result.toggle.mods) ||
           sig!="RK86KEYS" || ver!=1 || (autoFlag!=0 && autoFlag!=1) || !result.toggle.scan || result.toggle.scan>511 ||
           result.toggle.mods>7 || modifier(result.toggle.scan) || reserved(result.toggle))throw std::runtime_error("Invalid keyboard settings");
        result.automatic=autoFlag!=0;
        while(in>>std::ws && in.peek()!=std::char_traits<char>::eof()) {
            if(result.items.size()>=maxProfiles)throw std::runtime_error("Too many profiles");
            auto p=read(in);if(result.named(p.name))throw std::runtime_error("Duplicate profile");
            for(auto& l:p.layers) for(auto& v:l) for(auto c:v)
                if(c.same(result.toggle))throw std::runtime_error("Keyboard shortcut conflict");
            result.items.push_back(std::move(p));
        }
        if(result.selected>=result.items.size())throw std::runtime_error("Missing active profile");
        return result;
    }
};
}
