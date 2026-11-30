#include "../../firmware/src/MotionSampler.h"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iostream>

int main() {
    Wings::MotionSampler sampler;
    float acceleration[3]={0,1,0}, rotation[3]={0,0,0};
    bool available=true;
    unsigned reads=0;
    auto read=[&](float (&a)[3],float (&g)[3]) {
        ++reads;
        for(unsigned i=0;i<3;++i) { a[i]=acceleration[i]; g[i]=rotation[i]; }
        return available;
    };
    auto close=[](float a,float b) { return std::abs(a-b)<0.0001f; };
    auto input=sampler.sample(1000,read);
    assert(close(input.movement,0) && close(input.upwardAcceleration,0));
    sampler.sample(9999,read);
    assert(reads==1); // At most 100 Hz, independent of render rate.
    rotation[1]=0.8f;
    input=sampler.sample(11000,read);
    assert(close(input.rightWingForwardRate,0.8f));
    acceleration[1]=1.5f;
    input=sampler.sample(21000,read);
    assert(close(input.impact,0.5f) && close(input.upwardAcceleration,0.5f));
    available=false;
    assert(close(sampler.sample(31000,read).impact,0.5f));
    input=sampler.sample(121000,read);
    assert(close(input.impact,0) && close(input.rightWingForwardRate,0));
    available=true;
    acceleration[0]=0.6f; acceleration[1]=0.8f;
    rotation[1]=0; rotation[2]=0.4f;
    input=sampler.sample(131000,read);
    assert(close(input.rightWingRise,0.6f) && close(input.rollRate,0.4f));
    assert(close(input.movement,0)); // Recovery reinitializes gravity.

    Wings::MotionSampler wrap;
    acceleration[0]=0; acceleration[1]=1; rotation[2]=0;
    wrap.sample(UINT32_MAX-4999,read);
    const auto before=reads;
    input=wrap.sample(5000,read);
    assert(reads==before+1 && close(input.movement,0));
    std::cout << "Motion sampling tests passed\n";
}
