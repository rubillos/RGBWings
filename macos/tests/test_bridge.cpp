#include "../RGBWings-Sim/SimulatorBridge.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstring>
#include <vector>

int main() {
    assert(simPatternCount()==37);
    assert(simPixelCount()==147);
    std::vector<float> colors(simPixelCount()*2*4);
    uint32_t now=0;
    // These checks inspect steady-state effects. Settle each transition, then
    // reselect the same pattern to start its phase at zero without another fade.
    auto selectPattern=[&](uint16_t identifier) {
        simSelectPattern(identifier);
        simRender(now,colors.data());
        now+=300000; simRender(now,colors.data());
        now+=300000; simRender(now,colors.data());
        simSelectPattern(identifier);
    };
    for(unsigned index=0;index<simPatternCount();++index) {
        const auto identifier=simPatternID(index);
        assert(identifier!=28);
        assert(std::strlen(simPatternName(identifier))>0);
        selectPattern(identifier);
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
    // The simulator feeds the same directional and impact inputs as hardware.
    simSetBrightness(255);
    auto frame=[&] { simRender(now,colors.data()); now+=16667; };
    auto component=[&](unsigned wing,unsigned pixel,unsigned channel) {
        return colors[(wing*simPixelCount()+pixel)*4+channel];
    };
    selectPattern(46);
    frame();
    assert(component(0,68,0)>0 && component(0,68,0)==component(1,68,0));
    simSetMotion(0.7f,0);
    frame();
    assert(component(1,146,2)>0.65f); // Raised right wing, blue at the bottom.
    assert(component(0,68,0)>0.65f && component(0,68,1)>0.65f); // Lowered left, white at the top.
    simSetMotion(-0.7f,0);
    frame();
    assert(component(0,146,2)>0.65f && component(1,68,0)>0.65f);
    simSetBrightness(64);
    for(float lean : {0.7f,-0.7f}) {
        simSetMotion(lean,0);
        frame();
        const unsigned loweredWing=lean>0?0:1;
        for(unsigned channel=0;channel<3;++channel) {
            assert(component(loweredWing,68,channel)==1.0f);
            assert(component(1-loweredWing,68,channel)<=64.0f/255);
        }
    }
    simSetBrightness(255);
    simSetMotion(0,2.5f);
    frame();
    assert(component(1,68,0)>0.9f && component(0,68,0)<0.45f);
    simSetMotion(0,-2.5f);
    for(unsigned sample=0;sample<40;++sample) frame();
    assert(component(0,68,0)>0.9f && component(1,68,0)<0.45f);
    simSetMotion(0,0);
    for(float direction : {1.0f,-1.0f}) {
        selectPattern(46);
        simSetAcceleration(0,direction*0.19f);
        for(unsigned sample=0;sample<45;++sample) frame();
        simSetAcceleration(0,-direction*0.19f);
        for(unsigned sample=0;sample<4;++sample) frame();
        float linePeak=0, lineHeight=0;
        for(unsigned pixel=0;pixel<simPixelCount();++pixel) {
            const float white=std::min({component(0,pixel,0),component(0,pixel,1),component(0,pixel,2)});
            assert(white==std::min({component(1,pixel,0),component(1,pixel,1),component(1,pixel,2)}));
            if(white<=linePeak) continue;
            linePeak=white;
            float horizontal, vertical;
            simCoordinate((pixel+0.5f)/simPixelCount(),&horizontal,&vertical);
            lineHeight=1-vertical;
        }
        assert(linePeak>0.6f && direction*(lineHeight-0.5f)>0.2f);
    }
    selectPattern(46);
    simSetAcceleration(0,0);
    for(unsigned sample=0;sample<360;++sample) frame();
    const auto restingMotion=colors;
    for(float forward : {0.5f,-0.5f}) {
        selectPattern(46);
        simSetAcceleration(forward,0);
        for(unsigned sample=0;sample<360;++sample) frame();
        assert(colors==restingMotion);
    }
    selectPattern(46);
    simSetAcceleration(-0.03f,0.03f);
    for(unsigned sample=0;sample<360;++sample) frame();
    assert(colors==restingMotion);
    simSetAcceleration(0,0);
    selectPattern(41);
    frame();
    assert(component(0,0,2)==0);
    simTriggerImpact(1.15f);
    for(unsigned sample=0;sample<26;++sample) frame();
    assert(component(0,30,2)>0.05f && component(0,30,0)>0);
    assert(std::equal(colors.begin(),colors.begin()+simPixelCount()*4,colors.begin()+simPixelCount()*4));
    for(unsigned sample=0;sample<80;++sample) frame();
    assert(component(0,30,2)==0);
    auto wingLevel=[&](unsigned wing) {
        float total=0;
        for(unsigned pixel=0;pixel<simPixelCount();++pixel)
            for(unsigned channel=0;channel<3;++channel) total+=component(wing,pixel,channel);
        return total;
    };
    selectPattern(40);
    simSetMotion(0,-3); // Right turn advances the left comet.
    for(unsigned sample=0;sample<40;++sample) frame();
    assert(component(0,67,2)>0.7f && wingLevel(1)==0);
    simSetMotion(0,0);
    for(unsigned sample=0;sample<100;++sample) frame();
    assert(wingLevel(0)==0);
    simSetMotion(0,3);
    for(unsigned sample=0;sample<40;++sample) frame();
    assert(component(1,67,2)>0.7f && wingLevel(0)==0);

    selectPattern(42);
    simSetMotion(0.75f,0);
    for(unsigned sample=0;sample<100;++sample) frame();
    assert(wingLevel(0)>wingLevel(1)*2);

    selectPattern(43);
    simSetMotion(0,2); // Left turn opens the right fan.
    for(unsigned sample=0;sample<26;++sample) frame();
    assert(component(1,146,2)>0.5f && wingLevel(0)==0);
    simSetMotion(0,-2);
    for(unsigned sample=0;sample<23;++sample) frame();
    assert(wingLevel(0)<0.1f && wingLevel(1)<0.1f);
    for(unsigned sample=0;sample<26;++sample) frame();
    assert(component(0,146,2)>0.5f && wingLevel(1)==0);

    selectPattern(44);
    simSetMotion(0,0);
    frame();
    const float stars=wingLevel(0)+wingLevel(1);
    simSetMotion(0,3);
    for(unsigned sample=0;sample<16;++sample) frame();
    assert(wingLevel(0)+wingLevel(1)>stars*2);

    selectPattern(45);
    simSetMotion(0,0);
    frame();
    assert(wingLevel(0)+wingLevel(1)==0);
    for(unsigned sample=1;sample<=20;++sample) {
        simSetMotion(0.035f*sample,0);
        frame();
    }
    assert(wingLevel(0)+wingLevel(1)>1);
    for(unsigned sample=0;sample<300;++sample) frame();
    assert(wingLevel(0)+wingLevel(1)==0);
    simSetMotion(0,0);
    selectPattern(0); // Off must stay black.
    simRender(now,colors.data());
    for(unsigned index=0;index<colors.size();++index) if(index%4!=3) assert(colors[index]==0);
    selectPattern(32); // Wobble's W-channel white becomes neutral display RGB.
    simSetBrightness(128); simSetSpeed(100); simRender(now,colors.data());
    bool lit=false;
    for(unsigned offset=0;offset<colors.size();offset+=4) {
        assert(colors[offset]==colors[offset+1] && colors[offset]==colors[offset+2]);
        lit |= colors[offset]>0;
    }
    assert(lit);
    simSetBrightness(0); simRender(now,colors.data());
    for(unsigned index=0;index<colors.size();++index) if(index%4!=3) assert(colors[index]==0);
    // Breathe's default green reaches zero and full intensity at every speed.
    for(uint16_t speed : {10,100,200}) {
        selectPattern(4);
        simSetBrightness(255); simSetSpeed(speed);
        const uint32_t halfCycleMicros=250000000/speed;
        for(unsigned phase=0;phase<=4;++phase) {
            simRender(now,colors.data());
            const float expected=phase%2;
            for(unsigned offset=0;offset<colors.size();offset+=4) {
                assert(colors[offset]==0 && colors[offset+1]==expected && colors[offset+2]==0);
            }
            now+=halfCycleMicros;
        }
    }
    selectPattern(8); // Flash retains the firmware's real-time startup delay.
    simSetBrightness(255); simSetSpeed(200); simRender(now,colors.data());
    simRender(now+499999,colors.data());
    assert(colors[0]==0);
    float horizontal=0,vertical=0;
    assert(std::abs(simTipPosition()-68.0f/147)<0.0001f);
    simCoordinate(simTipPosition(),&horizontal,&vertical);
    assert(std::abs(horizontal-0.1f)<0.0001f && std::abs(vertical-0.022f)<0.0001f);
}
