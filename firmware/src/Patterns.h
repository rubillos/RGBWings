#pragma once
#include "RGBW_LED.h"

namespace Wings {
// Stable BLE identifiers; Adjust is outside the normal catalog.
enum class PatternID : uint16_t {
    Off = 0,
    Rainbow = 1,
    White = 2,
    Red = 3,
    Green = 4,
    Wave = 5,
    Fire = 6,
    Sparkles = 7,
    Flash = 8,
    ZigZag = 9,
    Flap = 10,
    Campfire = 11,
    FeatherTest = 12,
    FeatherChase = 13,
    Aurora = 14,
    Comet = 15,
    Heartbeat = 16,
    Embers = 17,
    Rain = 18,
    Prism = 19,
    Lightning = 20,
    TwinkleConstellation = 21,
    ColorTide = 22,
    PanoramaWave = 23,
    CenterRipple = 24,
    NorthernLights = 25,
    Horizon = 26,
    Pendulum = 27,
    ButterflyHeartbeat = 28,
    SplitAndRejoin = 29,
    Align = 30,
    Particles = 31,
    Wobble = 32,
    Boing = 33,
    BayBridge = 34,
    Pacifica = 35,
    TwinkleFox = 36,
    Lines = 37,
    FlowField = 38,
    Blue = 39,
    Adjust = 65535,
};

// Patterns own their rendering behavior and capability metadata.
struct Pattern {
    const PatternID id;
    const char* const name;
    const bool mirrors;
    const bool hasSpeed;
    const float cycleSeconds;
    constexpr Pattern(PatternID patternId, const char* patternName, bool mirrorsWings, bool supportsSpeed,
                      float cycleDuration=0)
        : id(patternId), name(patternName), mirrors(mirrorsWings), hasSpeed(supportsSpeed),
          cycleSeconds(cycleDuration) {}
    virtual ~Pattern() = default;
    virtual void render(RGBWCanvas& canvas, float seconds, unsigned wing) const = 0;
    // Queried after rendering. A negative marker means there is no defined cycle.
    virtual float cycleMarker(float seconds, unsigned wing) const;
};
// Special mapping pattern, selected by Adjust rather than the normal catalog.
struct AdjustPattern : Pattern {
    uint16_t index;
    uint8_t color;
    AdjustPattern(uint16_t pixel, uint8_t selectedColor)
        : Pattern(PatternID::Adjust,"Adjust",true,false), index(pixel), color(selectedColor) {}
    void render(RGBWCanvas& canvas,float,unsigned) const override {
        const RGBWPixel colors[]={colorWhiteW,colorRed,colorGreen,colorBlue};
        canvas.clear();
        auto pixel=colors[color<4?color:0]; pixel.direct=true;
        canvas.setPixel(pixel,index);
    }
};
const Pattern& pattern(uint16_t id);
inline const Pattern& pattern(PatternID id) { return pattern(static_cast<uint16_t>(id)); }
constexpr unsigned patternCount = static_cast<unsigned>(PatternID::Blue) + 1;
// Step through all normal patterns in alphabetical name order, with wraparound.
uint16_t stepAlphabeticalPattern(uint16_t id, int steps);
const char* catalog();
size_t catalogSize();
}
