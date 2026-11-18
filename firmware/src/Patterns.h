#pragma once
#include "RGBW_LED.h"

namespace Wings {
// Stable BLE identifiers; Adjust is outside the normal catalog.
enum class PatternID : uint16_t {
    Off = 0,
    Rainbow = 1,
    Breathe = 4,
    Wave = 5,
    Fire = 6,
    Sparkles = 7,
    Flash = 8,
    ZigZag = 9,
    Campfire = 11,
    FeatherTest = 12,
    FeatherChase = 13,
    Comet = 15,
    Heartbeat = 16,
    Embers = 17,
    Rain = 18,
    Lightning = 20,
    TwinkleConstellation = 21,
    ColorTide = 22,
    PanoramaWave = 23,
    NorthernLights = 25,
    Pendulum = 27,
    Align = 30,
    Wobble = 32,
    Boing = 33,
    BayBridge = 34,
    Pacifica = 35,
    TwinkleFox = 36,
    Lines = 37,
    FlowField = 38,
    WingtipTrails = 40,
    FootfallRipples = 41,
    LiquidLight = 42,
    FeatherFan = 43,
    Wake = 44,
    PendulumKick = 45,
    Motion = 46,
    Color = 47,
    Adjust = 65535,
};

// Wearer-relative signals. Rates use rad/s, acceleration and impact use g, and lean is sin(roll).
struct MotionInput {
    float rightWingRise=0, rightWingForwardRate=0, rollRate=0, impact=0, movement=0;
    float forwardAcceleration=0, upwardAcceleration=0;
};

// A color is either a hue in degrees or a four-bit R/G/B/W channel mask.
constexpr uint16_t noPatternColor = 0xffff;
constexpr uint16_t patternColorChannels = 0x1000;
constexpr bool validPatternColor(uint16_t value) {
    return value<360 || (value>=patternColorChannels && value<=patternColorChannels+15);
}
RGBWPixel patternColorPixel(uint16_t value);

// Patterns own their rendering behavior and capability metadata.
struct Pattern {
    const PatternID id;
    const char* const name;
    const bool mirrors;
    const bool hasSpeed;
    const float cycleSeconds;
    const uint16_t defaultColor;
    constexpr Pattern(PatternID patternId, const char* patternName, bool mirrorsWings, bool supportsSpeed,
                      float cycleDuration=0, uint16_t startColor=noPatternColor)
        : id(patternId), name(patternName), mirrors(mirrorsWings), hasSpeed(supportsSpeed),
          cycleSeconds(cycleDuration), defaultColor(startColor) {}
    virtual ~Pattern() = default;
    virtual void render(RGBWCanvas& canvas, float seconds, unsigned wing) const = 0;
    virtual void renderWithColor(RGBWCanvas& canvas,float seconds,unsigned wing,RGBWPixel) const {
        render(canvas,seconds,wing);
    }
    virtual void updateMotion(const MotionInput&,float,float,bool) const {}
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
constexpr unsigned firstMotionPatternID = static_cast<unsigned>(PatternID::WingtipTrails);
constexpr unsigned patternIDLimit = static_cast<unsigned>(PatternID::Color) + 1;
constexpr uint16_t retiredButterflyHeartbeatID = 28;
constexpr unsigned basePatternCount = 30;
constexpr unsigned patternCount = basePatternCount + static_cast<unsigned>(PatternID::Motion) + 1 - firstMotionPatternID;
inline bool isMotionPattern(uint16_t id) { return id>=firstMotionPatternID && id<=static_cast<unsigned>(PatternID::Motion); }
constexpr bool isRetiredPattern(uint16_t id) {
    return id==2 || id==3 || id==10 || id==14 || id==19 || id==24 || id==26 ||
           id==retiredButterflyHeartbeatID || id==29 || id==31 || id==39;
}
constexpr bool isSelectablePattern(uint16_t id) { return id<patternIDLimit && !isRetiredPattern(id); }
// Preserve the historical breathing migrations; other removed/unknown IDs use Wobble.
constexpr uint16_t restoredPatternID(uint16_t saved) {
    if(isSelectablePattern(saved)) return saved;
    if(saved==retiredButterflyHeartbeatID) return static_cast<uint16_t>(PatternID::Heartbeat);
    if(saved==2 || saved==3 || saved==39) return static_cast<uint16_t>(PatternID::Breathe);
    return static_cast<uint16_t>(PatternID::Wobble);
}
// Step through all normal patterns in alphabetical name order, with wraparound.
uint16_t stepAlphabeticalPattern(uint16_t id, int steps);
const char* catalog(bool motion=false);
size_t catalogSize(bool motion=false);
}
