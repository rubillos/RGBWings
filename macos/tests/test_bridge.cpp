#include "../RGBWings-Sim/SimulatorBridge.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>
#include <vector>

int main() {
    assert(simPatternCount()==40);
    assert(simPixelCount()==147);
    std::vector<float> colors(simPixelCount()*2*4);
    uint32_t now=0;
    for(uint16_t identifier=0;identifier<simPatternCount();++identifier) {
        assert(std::strlen(simPatternName(identifier))>0);
        simSelectPattern(identifier);
        simSetBrightness(128);
        simSetSpeed(100);
        for(unsigned frame=0;frame<90;++frame) {
            simRender(now,colors.data()); now+=16667;
            for(float component:colors) assert(std::isfinite(component) && component>=0 && component<=2);
            if(simPatternMirrors(identifier)) {
                assert(std::equal(colors.begin(),colors.begin()+simPixelCount()*4,
                                  colors.begin()+simPixelCount()*4));
            }
        }
    }
    simSelectPattern(0); // Off must stay black.
    simRender(now,colors.data());
    for(unsigned index=0;index<colors.size();++index) if(index%4!=3) assert(colors[index]==0);
    simSelectPattern(2); // W-channel white becomes neutral display RGB.
    simSetBrightness(128); simSetSpeed(100); simRender(now,colors.data());
    now+=2500000; simRender(now,colors.data());
    assert(colors[0]>0 && colors[0]==colors[1] && colors[1]==colors[2]);
    simSetBrightness(0); simRender(now,colors.data());
    assert(colors[0]==0 && colors[1]==0 && colors[2]==0);
    // Every breathing color reaches zero at both ends of its cycle, at all
    // supported speed extremes as well as the default speed.
    for(uint16_t identifier : {2,3,4,39}) {
        for(uint16_t speed : {10,100,200}) {
            simSelectPattern(identifier);
            simSetBrightness(255); simSetSpeed(speed);
            const uint32_t halfCycleMicros=250000000/speed;
            for(unsigned phase=0;phase<=4;++phase) {
                simRender(now,colors.data());
                for(unsigned index=0;index<colors.size();++index) {
                    if(index%4==3) continue;
                    if(phase%2==0) assert(colors[index]==0);
                }
                if(phase%2==1) {
                    const unsigned channel=identifier==39?2:identifier==4?1:0;
                    assert(colors[channel]==1);
                }
                now+=halfCycleMicros;
            }
        }
    }
    simSelectPattern(8); // Flash retains the firmware's real-time startup delay.
    simSetBrightness(255); simSetSpeed(200); simRender(now,colors.data());
    simRender(now+499999,colors.data());
    assert(colors[0]==0);
    float horizontal=0,vertical=0;
    assert(std::abs(simTipPosition()-68.0f/147)<0.0001f);
    simCoordinate(simTipPosition(),&horizontal,&vertical);
    assert(std::abs(horizontal-0.1f)<0.0001f && std::abs(vertical-0.022f)<0.0001f);
}
