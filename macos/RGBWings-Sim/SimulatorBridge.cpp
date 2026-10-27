// Compile the actual firmware implementations, rather than maintaining a port.
#include "../../firmware/src/RGBW_LED.cpp"
#include "../../firmware/src/Patterns.cpp"
#include "../../firmware/src/WingsState.h"
// Arduino SPI aliases are unused by the host; retain the real LED count header.
namespace { constexpr uint8_t MISO=0, MOSI=0; }
#include "../../firmware/src/hardware-defs.h"
#include "SimulatorBridge.h"

namespace {
Wings::State state;
Wings::Engine engine;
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
const char *simPatternName(uint16_t identifier) { return Wings::pattern(identifier).name; }
bool simPatternHasSpeed(uint16_t identifier) { return Wings::pattern(identifier).hasSpeed; }
bool simPatternMirrors(uint16_t identifier) { return Wings::pattern(identifier).mirrors; }
unsigned simPixelCount() { return num_leds_per_strip; }
void simSelectPattern(uint16_t identifier) {
    if(identifier>=Wings::patternCount) return;
    state.patternID=identifier;
    ++state.restart;
}
void simSetBrightness(uint8_t brightness) { state.brightness=brightness; }
void simSetSpeed(uint16_t speed) { state.speed=std::clamp<uint16_t>(speed,10,200); }
void simRender(uint32_t microseconds,float *colors) {
    engine.render(state,canvases[0],canvases[1],microseconds);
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
