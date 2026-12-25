#pragma once
#include <cstdint>
#include <algorithm>
#include <cstring>
// 24 -> 48 -> 16 kHz polyphase FIR. 63 taps, Hamming window, 7 kHz cutoff.
struct Downsample {
    int16_t tail[31]{};
    void process(const int16_t* in, int16_t* out) {
        static constexpr int16_t taps[] = {-7,40,64,38,-35,-107,-107,0,160,236,113,-176,-413,-348,75,583,723,235,-639,-1215,-856,422,1757,1932,345,-2253,-3892,-2507,2601,9966,16487,19088,16487,9966,2601,-2507,-3892,-2253,345,1932,1757,422,-856,-1215,-639,235,723,583,75,-348,-413,-176,113,236,160,0,-107,-107,-35,38,64,40,-7};
        for(int i=0;i<960;++i) {
            int64_t total=0;
            for(int j=(3*i)&1;j<63;j+=2) {
                int k=(3*i-j)/2;
                total+=int32_t(taps[j])*(k<0 ? tail[k+31] : in[k]);
            }
            out[i]=std::clamp<int>(int((total+16384)>>15),-32768,32767);
        }
        memcpy(tail,in+1440-31,sizeof(tail));
    }
};
