#include "../main/resample.h"
#include <cassert>
#include <cmath>
#include <cstdio>
static double gain(int hz) {
    Downsample filter;
    double sum=0;
    for(int k=0;k<4;++k){
        int16_t in[1440],out[960];
        for(int i=0;i<1440;++i) in[i]=12000*sin(6.283185307179586*hz*(i+1440*k)/24000.);
        filter.process(in,out);
        if(k) for(int x:out) sum+=double(x)*x;
    }
    return sqrt(2*sum/2880)/12000;
}
int main(){
    printf("1kHz gain %.5f, 10kHz gain %.5f\n",gain(1000),gain(10000));
    assert(gain(1000)>.97 && gain(1000)<1.03 && gain(10000)<.01);
}
