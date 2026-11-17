// Compile the actual firmware implementations, rather than maintaining a port.
#include "../../firmware/src/RGBW_LED.cpp"
#include "../../firmware/src/Patterns.cpp"
#include "../../firmware/src/WingsState.h"
#include "../../firmware/src/WingStripConfig.h"
#include "SimulatorBridge.h"

namespace {
Wings::State state;
Wings::Engine engine;
Wings::MotionInput motionInput;
float previousLean=0;
uint32_t lastRender=0;
RGBWPixel storage[2][num_leds_per_strip];
RGBWCanvas canvases[]={
    RGBWCanvas(storage[0],num_leds_per_strip),
    RGBWCanvas(storage[1],num_leds_per_strip)
};
struct Startup {
    Startup() {
        state.patternID=static_cast<uint16_t>(Wings::PatternID::Rainbow);
        state.brightness=255;
        state.pixelCount=num_leds_per_strip;
    }
} startup;
}
unsigned simPatternCount() { return Wings::patternCount; }
uint16_t simPatternID(unsigned index) {
    for(uint16_t id=0;id<Wings::patternIDLimit;++id) {
        if(Wings::isSelectablePattern(id) && index--==0) return id;
    }
    return static_cast<uint16_t>(Wings::PatternID::Off);
}
const char *simPatternName(uint16_t identifier) { return Wings::pattern(identifier).name; }
bool simPatternHasSpeed(uint16_t identifier) { return Wings::pattern(identifier).hasSpeed; }
bool simPatternMirrors(uint16_t identifier) { return Wings::pattern(identifier).mirrors; }
bool simPatternUsesMotion(uint16_t identifier) { return Wings::isMotionPattern(identifier); }
void simSetMotion(float rightWingRise,float rightWingForwardRate) {
    motionInput.rightWingRise=std::clamp(rightWingRise,-0.99f,0.99f);
    motionInput.rightWingForwardRate=rightWingForwardRate;
}
void simSetAcceleration(float forward,float upward) {
    motionInput.forwardAcceleration=forward;
    motionInput.upwardAcceleration=upward;
}
void simTriggerImpact(float strength) { motionInput.impact=strength; }
unsigned simPixelCount() { return num_leds_per_strip; }
float simTipPosition() { return Wings::stripTip; }
void simSelectPattern(uint16_t identifier) {
    if(!Wings::isSelectablePattern(identifier)) return;
    state.patternID=identifier;
    ++state.restart;
}
void simSetBrightness(uint8_t brightness) { state.brightness=brightness; }
void simSetSpeed(uint16_t speed) { state.speed=std::clamp<uint16_t>(speed,10,200); }
void simRender(uint32_t microseconds,float *colors) {
    const float dt=(microseconds-lastRender)*1e-6f;
    const float lean=std::asin(motionInput.rightWingRise);
    motionInput.rollRate=dt>0 && dt<0.1f ? std::clamp((lean-previousLean)/dt,-4.0f,4.0f) : 0;
    motionInput.movement=motionInput.impact;
    lastRender=microseconds;
    previousLean=lean;
    auto frameMotion=motionInput;
    frameMotion.upwardAcceleration+=frameMotion.impact;
    engine.render(state,canvases[0],canvases[1],microseconds,false,frameMotion);
    motionInput.impact=0;
    for(unsigned wing=0;wing<2;++wing) {
        for(unsigned index=0;index<num_leds_per_strip;++index) {
            const auto pixel=storage[wing][index].corrected(canvases[wing].gamma);
            const unsigned offset=(wing*num_leds_per_strip+index)*4;
            colors[offset]=(float(pixel.r)+pixel.w)/255;
            colors[offset+1]=(float(pixel.g)+pixel.w)/255;
            colors[offset+2]=(float(pixel.b)+pixel.w)/255;
            colors[offset+3]=1;
        }
    }
}

void simCoordinate(float position,float *horizontal,float *vertical) {
    *horizontal=1-Wings::tideHeight(position,true);
    *vertical=1-Wings::tideHeight(position,false);
}
