#pragma once
#include "debug.hpp"
#include <cctype>
#include <map>
#include <sstream>

namespace rk::assembly {
inline std::string trim(std::string s) {
    auto i=s.find_first_not_of(" \t\r");
    return i==std::string::npos?"":s.substr(i,s.find_last_not_of(" \t\r")-i+1);
}
inline std::string upper(std::string s) {
    for(char& c:s) if(c>='a' && c<='z') c=char(c-'a'+'A');
    return s;
}
struct Line {std::string label,mnemonic;std::vector<std::string> operands;};
inline Line split(std::string s) {
    bool quoted=false;
    for(size_t i=0;i<s.size();++i) {
        if(s[i]=='\'') quoted=!quoted;
        if(s[i]==';' && !quoted) {s.resize(i);break;}
    }
    if(quoted) throw std::runtime_error("Missing closing quote");
    s=trim(s);Line l;
    auto colon=s.find(':');
    if(colon<s.find_first_of(" \t")) {
        l.label=upper(trim(s.substr(0,colon)));
        if(l.label.empty() || std::isdigit(static_cast<unsigned char>(l.label.front())) ||
           l.label.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789")!=std::string::npos)
            throw std::runtime_error("Invalid label");
        s=trim(s.substr(colon+1));
    }
    auto sep=s.find_first_of(" \t");l.mnemonic=upper(s.substr(0,sep));
    if(sep==std::string::npos) return l;
    s=trim(s.substr(sep));if(s.empty()) return l;
    size_t start=0;
    for(size_t i=0;i<=s.size();++i) {
        if(i<s.size() && s[i]=='\'') quoted=!quoted;
        if(i==s.size() || (s[i]==',' && !quoted)) {l.operands.push_back(trim(s.substr(start,i-start)));start=i+1;}
    }
    return l;
}
inline unsigned number(std::string s,const std::map<std::string,unsigned>& labels) {
    if(s.size()==3 && s.front()=='\'' && s.back()=='\'') return byte(s[1]);
    s=upper(s);
    if(auto it=labels.find(s);it!=labels.end()) return it->second;
    int base=10;
    if(s.starts_with("0X")) {base=16;s.erase(0,2);}
    else if(s.ends_with("H")) {base=16;s.pop_back();}
    unsigned v=0;
    auto r=std::from_chars(s.data(),s.data()+s.size(),v,base);
    if(s.empty() || r.ec!=std::errc{} || r.ptr!=s.data()+s.size() || v>65535)
        throw std::runtime_error("Unknown label or invalid number: "+s);
    return v;
}
struct Encoding {Line pattern;byte op,length;};
inline const std::vector<Encoding>& encodings() {
    static const auto entries=[] {
        std::vector<Encoding> v;
        for(unsigned op=0;op<256;++op) {
            if((op<64 && !(op&7) && op!=0) || op==0xcb || op==0xd9 || op==0xdd || op==0xed || op==0xfd) continue;
            auto d=decode(byte(op),0xa5,0x5a);
            v.push_back({split(d.text),byte(op),byte(d.bytes)});
        }
        return v;
    }();
    return entries;
}
struct Program {Tape block;word entry;};
inline Program assemble(const std::string& source) {
    std::map<std::string,unsigned> labels;std::vector<byte> data;
    unsigned origin=0,entry=0,lineno=0;
    try {
        for(bool emit:{false,true}) {
            unsigned pc=0;bool started=false;
            lineno=0;
            auto put=[&](unsigned v) {
                if(pc>65535) throw std::runtime_error("Address overflow");
                if(!started) {origin=entry=pc;started=true;}
                if(emit) data.push_back(byte(v));
                ++pc;
            };
            std::istringstream input(source);
            for(std::string line;std::getline(input,line);) {
                ++lineno;auto l=split(line);
                if(!emit && !l.label.empty() && !labels.emplace(l.label,pc).second)
                    throw std::runtime_error("Duplicate label: "+l.label);
                if(l.mnemonic.empty()) continue;
                auto count=l.operands.size();
                if(l.mnemonic=="END") {
                    if(count>1) throw std::runtime_error("END accepts one optional entry address");
                    if(emit && count) entry=number(l.operands[0],labels);
                    break;
                }
                if(l.mnemonic=="ORG") {
                    if(count!=1) throw std::runtime_error("ORG requires an address");
                    auto target=number(l.operands[0],labels);
                    if(started && target<pc) throw std::runtime_error("Backward ORG");
                    if(started) while(pc<target) put(0);
                    pc=target;continue;
                }
                if(l.mnemonic=="DB" || l.mnemonic=="DW") {
                    if(!count) throw std::runtime_error("Missing data");
                    for(const auto& o:l.operands) {
                        if(l.mnemonic=="DB" && o.size()>=2 && o.front()=='\'' && o.back()=='\'') {
                            for(size_t i=1;i+1<o.size();++i) put(byte(o[i]));
                        } else {
                            auto v=emit?number(o,labels):0;
                            if(l.mnemonic=="DB" && v>255) throw std::runtime_error("Byte out of range");
                            put(v);if(l.mnemonic=="DW") put(v>>8);
                        }
                    }
                    continue;
                }
                const Encoding* found=nullptr;
                std::string operand;
                for(auto& e:encodings()) {
                    if(e.pattern.mnemonic!=l.mnemonic || e.pattern.operands.size()!=count) continue;
                    bool fits=true;
                    for(size_t j=0;j<count;++j) {
                        auto& a=e.pattern.operands[j];
                        if(a=="A5H" || a=="5AA5H") operand=l.operands[j];
                        else if(a!=upper(l.operands[j])) fits=false;
                    }
                    if(fits) {found=&e;break;}
                }
                if(!found) throw std::runtime_error("Unknown instruction or operands: "+l.mnemonic);
                put(found->op);
                if(found->length>1) {
                    unsigned v=emit?number(operand,labels):0;
                    if(found->length==2 && v>255) throw std::runtime_error("Byte out of range");
                    put(v);if(found->length==3) put(v>>8);
                }
            }
        }
        if(data.empty()) throw std::runtime_error("No code");
        return {{word(origin),std::move(data)},word(entry)};
    } catch(const std::exception& e) {throw std::runtime_error("Line "+std::to_string(lineno)+": "+e.what());}
}
}
