#pragma once
#include "devices/i8275.hpp"
#include <vector>

namespace rk {
// This module is platform independent so presentation can be tested without a window.
enum class Palette:int { Green,Amber,White,Digital };
struct Display {
    Palette palette=Palette::Green;
    int brightness=100,contrast=100,glow=20,scale=0;
    bool scanlines=true;
};
struct Raster {int w=0,h=0;std::vector<uint32_t> rgb;};
inline Raster render(const Frame& frame,const std::array<byte,1024>& glyph,const Display& display) {
    int w=6*frame.cols(), h=frame.lines()*frame.rows();
    std::vector<byte> mask(w*h,0);
    if(frame.enabled) for(int y=0;y<frame.rows();++y) for(int x=0;x<frame.cols();++x) {
        auto [ch,attr]=frame.cells[y*128+x];
        for(int line=0;line<frame.lines();++line) {
            int scan=(frame.cfg[3]&128)?(line+frame.lines()-1)%frame.lines():line;
            int underline=frame.cfg[2]>>4;
            bool blank=underline>=8 && (line==0 || line+1==frame.lines());
            bool lit=line==underline && (attr&32);
            if(ch>=0xc0) {
                int code=(ch>>2)&15;
                unsigned suppressed=line<underline?0x1113:line==underline?0x1000:0x018c;
                blank=(suppressed>>code)&1;
                lit=line==underline && ((0x0590>>code)&1);
                attr=ch&3;
            }
            byte bits=byte(~glyph[(ch&127)*8+(scan&7)]);
            if(blank || ((attr&2) && !(frame.number&32))) bits=0;
            unsigned shape=(frame.cfg[3]>>4)&3;
            bool cursor=x==frame.cx && y==frame.cy && ((shape&2)||!(frame.number&16));
            if(lit || (cursor && (shape&1) && line==underline)) bits=63;
            if(bool(attr&16)!=(cursor && !(shape&1))) bits^=63;
            for(int k=0;k<6;++k) if(bits&(32>>k))
                mask[(y*frame.lines()+line)*w+x*6+k]=(attr&1)?255:216;
        }
    }
    constexpr int colors[][2][3]={
        {{2,10,4},{138,244,156}},{{12,7,2},{255,190,87}},
        {{7,8,9},{224,228,230}},{{0,0,0},{255,255,255}}
    };
    bool analog=display.palette!=Palette::Digital;
    // Split each source line into two output lines. The scanline is stationary.
    int factor=analog && display.scanlines?2:1;
    Raster result{w,h*factor,std::vector<uint32_t>(w*h*factor)};
    std::array<uint32_t,256> light{},shade{};
    const auto& palette=colors[int(display.palette)];
    for(int i=0;i<256;i++) {
        for(int k=0;k<3;k++) {
            int v=palette[0][k]+(palette[1][k]-palette[0][k])*i*display.contrast/21600;
            v=std::clamp(v*display.brightness/100,0,255);
            light[i]=(light[i]<<8)|unsigned(v);
            shade[i]=(shade[i]<<8)|unsigned((v*74+palette[0][k]*26)/100);
        }
    }
    for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
        int i=y*w+x, value=mask[i];
        if(analog && display.glow) {
            int halo=(x?mask[i-1]:0)+(x+1<w?mask[i+1]:0)+(y?mask[i-w]:0)+(y+1<h?mask[i+w]:0);
            value=std::min(255,value+halo*display.glow/800);
        }
        size_t dst=size_t(y*factor)*w+x;result.rgb[dst]=light[value];
        if(factor==2) result.rgb[dst+w]=shade[value];
    }
    return result;
}
}
