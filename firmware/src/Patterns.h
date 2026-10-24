#pragma once
#include "RGBW_LED.h"

namespace Wings {
// Patterns own their rendering behavior and capability metadata.
struct Pattern {
    const uint16_t id;
    const char* const name;
    const bool mirrors;
    const bool hasSpeed;
    constexpr Pattern(uint16_t i, const char* n, bool m, bool s)
        : id(i), name(n), mirrors(m), hasSpeed(s) {}
    virtual ~Pattern() = default;
    virtual void render(RGBWCanvas& canvas, float seconds, unsigned wing) const = 0;
};
// Special mapping pattern, selected by Adjust rather than the normal catalog.
struct AdjustPattern : Pattern {
    uint16_t index;
    uint8_t color;
    AdjustPattern(uint16_t pixel, uint8_t selectedColor)
        : Pattern(65535,"Adjust",true,false), index(pixel), color(selectedColor) {}
    void render(RGBWCanvas& canvas,float,unsigned) const override {
        const RGBWPixel colors[]={colorWhiteW,colorRed,colorGreen,colorBlue};
        canvas.clear();
        auto pixel=colors[color<4?color:0]; pixel.direct=true;
        canvas.setPixel(pixel,index);
    }
};
const Pattern& pattern(uint16_t id);
constexpr unsigned patternCount = 12;
const char* catalog();
}
