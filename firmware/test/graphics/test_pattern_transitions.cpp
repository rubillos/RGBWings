#include "WingsState.h"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace Wings;

int main() {
    RGBWPixel leftPixels[147],rightPixels[147];
    RGBWCanvas left(leftPixels,147,255),right(rightPixels,147,255);
    auto dark=[&] {
        for(auto* canvas : {&left,&right}) for(size_t index=0;index<canvas->count;++index) {
            const auto pixel=canvas->pixels[index].corrected(canvas->gamma);
            for(auto channel:pixel.col) assert(channel==0);
        }
    };
    auto select=[](State& state,PatternID identifier) {
        const uint16_t value=static_cast<uint16_t>(identifier);
        const uint8_t command[]={5,0,1,0,uint8_t(value),uint8_t(value>>8)};
        assert(state.apply(command,sizeof(command))==0);
    };
    for(uint16_t speed : {10,100,200}) {
        State state; state.patternID=static_cast<uint16_t>(PatternID::Color);
        state.brightness=255; state.speed=speed;
        Engine engine;
        engine.render(state,left,right,0); // Boot is immediate.
        assert(leftPixels[0].corrected(left.gamma).w==255);
        select(state,PatternID::Align);
        engine.render(state,left,right,60000,true);
        assert(leftPixels[0].corrected(left.gamma).w==255);
        engine.render(state,left,right,210000);
        for(const auto& pixel:leftPixels) assert(pixel.w==127 && pixel.r==0);
        engine.render(state,left,right,360000);
        dark();
        assert(engine.phase==0 && engine.displayedState.patternID==state.patternID);
        engine.render(state,left,right,510000);
        assert(leftPixels[0].w==127 && leftPixels[70].w==0);
        engine.render(state,left,right,660000);
        assert(leftPixels[0].corrected(left.gamma).w==255);
        assert(engine.transition==Engine::Transition::None && state.brightness==255 && state.speed==speed);
        // Selecting the same pattern restarts it without a fade.
        select(state,PatternID::Align);
        engine.render(state,left,right,720000,true);
        assert(engine.transition==Engine::Transition::None && engine.phase==0);
        select(state,PatternID::Off);
        engine.render(state,left,right,780000,true);
        assert(leftPixels[0].corrected(left.gamma).w==255);
        engine.render(state,left,right,1080000);
        dark();
        engine.render(state,left,right,1380000);
        dark();
    }
    // Outgoing animation continues; the incoming phase starts only at black.
    {
        State state; state.patternID=static_cast<uint16_t>(PatternID::Rainbow); state.brightness=255;
        Engine engine;
        engine.render(state,left,right,0);
        engine.render(state,left,right,60000);
        select(state,PatternID::Color);
        engine.render(state,left,right,120000,true);
        engine.render(state,left,right,270000);
        assert(std::abs(engine.phase-0.27)<0.0001);
        engine.render(state,left,right,420000);
        assert(engine.phase==0); dark();
    }
    // Rapid selections keep dimming the outgoing effect and use the latest target.
    {
        State state; state.patternID=static_cast<uint16_t>(PatternID::Color); state.brightness=255;
        Engine engine; engine.render(state,left,right,0);
        select(state,PatternID::Align); engine.render(state,left,right,60000,true);
        engine.render(state,left,right,210000);
        select(state,PatternID::Rainbow); engine.render(state,left,right,240000,true);
        assert(leftPixels[0].w>=101 && leftPixels[0].w<=102 && engine.fadeStartedAt==60000);
        engine.render(state,left,right,360000);
        dark(); assert(engine.displayedState.patternID==static_cast<uint16_t>(PatternID::Rainbow));
        engine.render(state,left,right,450000);
        const float previousLevel=engine.fadeLevel;
        select(state,PatternID::Color); engine.render(state,left,right,480000,true);
        assert(engine.fadeLevel==previousLevel); // No bright jump when fade-in is interrupted.
        engine.render(state,left,right,780000); dark();
        engine.render(state,left,right,1080000);
        assert(leftPixels[0].corrected(left.gamma).w==255);
        // Adjust interrupts the fade immediately and remains independent of brightness.
        select(state,PatternID::Align); engine.render(state,left,right,1140000,true);
        state.adjusting=true; state.brightness=0; state.pixelIndex=73;
        engine.render(state,left,right,1170000);
        assert(leftPixels[73].w==255 && leftPixels[72].w==0);
        assert(engine.transition==Engine::Transition::None);
        state.adjusting=false; engine.render(state,left,right,1200000);
        assert(engine.transition==Engine::Transition::None);
    }
    // Autonomous cycling uses exactly the same transition without any phone input.
    {
        State state; state.patternID=static_cast<uint16_t>(PatternID::Color); state.brightness=255;
        Engine engine; engine.render(state,left,right,0);
        state.cycling=true; state.markedPatterns=(uint64_t(1)<<47) | (uint64_t(1)<<30);
        state.cycleStartedAt=0;
        assert(state.advanceCycle(30000000));
        engine.render(state,left,right,30000000);
        assert(engine.transition==Engine::Transition::FadeOut);
        engine.render(state,left,right,30300000); dark();
        engine.render(state,left,right,30600000);
        assert(leftPixels[0].corrected(left.gamma).w==255);
    }
    // Direct-output motion highlights also fade, without altering requested brightness.
    {
        State state; state.patternID=static_cast<uint16_t>(PatternID::Color); state.brightness=64;
        MotionInput motion; motion.rightWingRise=0.7f;
        Engine engine; engine.render(state,left,right,0);
        select(state,PatternID::Motion); engine.render(state,left,right,60000,true,motion);
        engine.render(state,left,right,360000,false,motion); dark();
        engine.render(state,left,right,510000,false,motion);
        assert(leftPixels[68].w>=126 && leftPixels[68].w<=127 && state.brightness==64);
        engine.render(state,left,right,660000,false,motion);
        assert(leftPixels[68].corrected(left.gamma).w==255);
    }
    // Flash's half-second startup wait includes the outgoing fade.
    {
        State state; state.patternID=static_cast<uint16_t>(PatternID::Color); state.brightness=255;
        Engine engine; engine.render(state,left,right,0);
        select(state,PatternID::Flash); engine.render(state,left,right,60000,true);
        engine.render(state,left,right,360000);
        assert(engine.flashStartupRemaining==200000 && engine.phase==0); dark();
        engine.render(state,left,right,570000);
        assert(leftPixels[67].corrected(left.gamma).w>0);
    }
    // Unsigned elapsed time keeps both 0.3-second fades correct across clock wrap.
    {
        State state; state.patternID=static_cast<uint16_t>(PatternID::Color); state.brightness=255;
        Engine engine;
        const uint32_t start=UINT32_MAX-60000;
        engine.render(state,left,right,start-1);
        select(state,PatternID::Align); engine.render(state,left,right,start,true);
        engine.render(state,left,right,start+150000u); assert(leftPixels[0].w==127);
        engine.render(state,left,right,start+300000u); dark();
        engine.render(state,left,right,start+450000u); assert(leftPixels[0].w==127);
        engine.render(state,left,right,start+600000u); assert(leftPixels[0].corrected(left.gamma).w==255);
    }
    std::cout << "Pattern transition tests passed\n";
}
