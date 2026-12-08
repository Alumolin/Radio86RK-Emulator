// Minimal CP/M console services for unmodified Intel 8080 diagnostic programs.
#include "core/cpu.hpp"
#include <array>
#include <fstream>
#include <iostream>

struct Memory {
    std::array<rk::byte,65536> bytes{};
    rk::byte read(rk::word addr) const {return bytes[addr];}
    void write(rk::word addr,rk::byte value) {bytes[addr]=value;}
    rk::byte in(rk::byte) const {return 0;}
    void out(rk::byte,rk::byte) {}
};
int main(int argc,char** argv) {
    if(argc!=2) {std::cerr<<"usage: diagnostic program.com\n";return 2;}
    Memory memory;
    std::ifstream file(argv[1],std::ios::binary|std::ios::ate);
    auto size=file.tellg();
    if(size<=0 || size>0xff00) return 2;
    file.seekg(0);
    if(!file.read(reinterpret_cast<char*>(memory.bytes.data()+0x100),size)) return 2;
    rk::Cpu<Memory> cpu{memory};cpu.pc=0x100;
    for(uint64_t instructions=0;instructions<40000000000ull;++instructions) {
        if(!cpu.pc) return 0;
        if(cpu.pc!=5) {cpu.step();continue;}
        if(cpu.r[1]==2) std::cout.put(cpu.r[3]);
        if(cpu.r[1]==9) {
            unsigned p=cpu.pair(1);
            while(p<memory.bytes.size() && memory.bytes[p]!='$') std::cout.put(memory.bytes[p++]);
        }
        cpu.pc=cpu.pop();
    }
    std::cerr<<"Instruction limit reached\n";return 1;
}
