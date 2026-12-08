#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <array>

// Submit fixed-size PCM blocks to the system's default wave output.
class Speaker {
    static constexpr int count=6, block=512, rate=22050;
    HWAVEOUT device{};
    std::array<std::array<short,block>,count> samples{};
    std::array<WAVEHDR,count> headers{};
    int current=0, used=0, phase=0;
    float baseline=0;
public:
    void open() {
        WAVEFORMATEX fmt{WAVE_FORMAT_PCM,1,rate,rate*2,2,16,0};
        if(waveOutOpen(&device,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR) {device=nullptr;return;}
        for(int i=0;i<count;i++) {
            headers[i].lpData=reinterpret_cast<char*>(samples[i].data());
            headers[i].dwBufferLength=block*2;
            waveOutPrepareHeader(device,&headers[i],sizeof(WAVEHDR));
        }
    }
    void advance(int ticks,bool beeper,bool cassette) {
        if(!device) return;
        phase+=ticks*rate;
        while(phase>=1777778) {
            phase-=1777778;
            if(headers[current].dwFlags&WHDR_INQUEUE) continue;
            float value=(beeper?5000.f:0.f)+(cassette?3500.f:0.f);
            baseline+=(value-baseline)*0.009f;
            samples[current][used++]=short(value-baseline);
            if(used==block) {
                waveOutWrite(device,&headers[current],sizeof(WAVEHDR));
                current=(current+1)%count;used=0;
            }
        }
    }
    ~Speaker() {
        if(!device) return;
        waveOutReset(device);
        for(auto &h:headers) waveOutUnprepareHeader(device,&h,sizeof(h));
        waveOutClose(device);
    }
};
