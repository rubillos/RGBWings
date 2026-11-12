#pragma once
#include "WingStripConfig.h"
#include "Patterns.h"
#include <array>
#include <algorithm>

namespace Wings {
struct State {
    uint16_t patternID=static_cast<uint16_t>(PatternID::Wobble);
    uint8_t brightness=64;
    uint16_t speed=100;
    uint32_t restart=0;
    bool adjusting=false;
    uint16_t pixelIndex=0, pixelCount=num_leds_per_strip;
    uint8_t dotColor=0; // White, Red, Green, Blue.

    uint8_t brightnessLimitPercent=100; // Effective brightness; 100 means unrestricted.

    uint16_t leftAverageMA=65535, rightAverageMA=65535, currentLimitMA=3000, rightCurrentLimitMA=3000;

    // Zero-initialized slots use the pattern default. Overrides store the color plus one.
    std::array<uint16_t,patternIDLimit> colorOverrides{};
    uint16_t color() const {
        const auto fallback=pattern(patternID).defaultColor;
        if(fallback==noPatternColor || !colorOverrides[patternID]) return fallback;
        return colorOverrides[patternID]-1;
    }

    std::array<uint8_t,29> bytes() const {
        const uint16_t selectedColor=color();
        return {5,uint8_t(adjusting || pattern(patternID).mirrors?0:1),uint8_t(patternID),uint8_t(patternID>>8),
                brightness,uint8_t(speed),uint8_t(speed>>8),uint8_t(patternID),uint8_t(patternID>>8),
                brightness,uint8_t(speed),uint8_t(speed>>8),uint8_t(adjusting),
                uint8_t(pixelIndex),uint8_t(pixelIndex>>8),dotColor,uint8_t(pixelCount),uint8_t(pixelCount>>8),brightnessLimitPercent,
                uint8_t(leftAverageMA),uint8_t(leftAverageMA>>8),uint8_t(rightAverageMA),uint8_t(rightAverageMA>>8),
                uint8_t(currentLimitMA),uint8_t(currentLimitMA>>8),uint8_t(rightCurrentLimitMA),uint8_t(rightCurrentLimitMA>>8),
                uint8_t(selectedColor),uint8_t(selectedColor>>8)};
    }
    // Caller rejects <3-byte headers; no sequence/command exists to correlate.
    uint8_t apply(const uint8_t* d,size_t size) {
        if(size<4) return 3;
        uint8_t cmd=d[2];
        if(cmd>=1 && cmd<=3 && size!=(cmd==2?5:6)) return 3;
        if((cmd==5 || cmd==6) && size!=8) return 3;
        if(cmd==7 && size!=4) return 3;
        if(d[0]!=5) return 1;
        if(cmd<1 || cmd==4 || cmd>7) return 2;
        if(d[3]!=0) return 4;
        if(cmd==7) return 0; // The controller handles the fuel-gauge writes.
        if(cmd==6) {
            const uint16_t id=uint16_t(d[4]) | uint16_t(d[5])<<8;
            const uint16_t value=uint16_t(d[6]) | uint16_t(d[7])<<8;
            const auto defaultColor=pattern(patternID).defaultColor;
            if(id!=patternID || defaultColor==noPatternColor || adjusting || !validPatternColor(value)) return 5;
            colorOverrides[id]=value==defaultColor ? 0 : value+1;
            return 0;
        }
        if(cmd==5) {
            uint16_t index=uint16_t(d[5]) | uint16_t(d[6])<<8;
            if(d[4]>1 || index>=pixelCount || d[7]>3) return 5;
            adjusting=d[4]; pixelIndex=index; dotColor=d[7];
            return 0;
        }
        uint16_t value=d[4];
        if(cmd!=2) value |= uint16_t(d[5])<<8;
        if(cmd==1 && !isSelectablePattern(value)) return 6;
        if(cmd==3 && (value<10 || value>200 || !pattern(patternID).hasSpeed)) return 5;
        if(cmd==1) {patternID=value; adjusting=false; ++restart;}
        if(cmd==2) brightness=uint8_t(value);
        if(cmd==3) speed=value;
        return 0;
    }
};
struct Engine {
    uint32_t lastMicros=0, restart=UINT32_MAX;
    double phase=0;
    uint32_t flashStartupRemaining=500000;
    uint16_t previousSpeed=100;
    int previousBrightness=-1;
    std::array<float,2> previousCycles{-1,-1};
    bool wasAdjusting=false;
    bool reportInitialCycle=true;
    bool render(const State& s, RGBWCanvas& left, RGBWCanvas& right,uint32_t now,
                bool selectedByCommand=false,const MotionInput& motion={}) {
        const bool restarted=restart!=s.restart;
        const float realDelta=restarted?0:std::min(0.05f,uint32_t(now-lastMicros)*1e-6f);
        const float simulationDelta=realDelta*previousSpeed/100;
        if(restarted) {
            phase=0; restart=s.restart; flashStartupRemaining=500000;
            previousCycles={-1,-1};
            reportInitialCycle=!selectedByCommand;
        } else {
            uint32_t elapsedMicros=uint32_t(now-lastMicros);
            if(s.patternID==static_cast<uint16_t>(PatternID::Flash)) {
                const uint32_t waiting=std::min(elapsedMicros,flashStartupRemaining);
                flashStartupRemaining-=waiting;
                elapsedMicros-=waiting;
            }
            phase += double(elapsedMicros)/1000000.0 * previousSpeed/100;
        }
        lastMicros=now; previousSpeed=s.speed;
        // Keep float animation time bounded during long-running operation.
        if(phase>3600) phase-=3600;
        if(previousBrightness!=s.brightness) {
            left.setLEDBrightness(s.brightness); right.setLEDBrightness(s.brightness);
            previousBrightness=s.brightness;
        }
        const bool resumedFromAdjust=wasAdjusting && !restarted;
        wasAdjusting=s.adjusting;
        if(s.adjusting) {
            AdjustPattern adjust(s.pixelIndex,s.dotColor);
            adjust.render(left,0,0); adjust.render(right,0,1);
            return false;
        }
        const auto& p=pattern(s.patternID);
        if(s.patternID==static_cast<uint16_t>(PatternID::Flash) && flashStartupRemaining>0) {
            left.clear(); right.clear();
            return false;
        }
        p.updateMotion(motion,realDelta,simulationDelta,restarted || resumedFromAdjust);
        const RGBWPixel color=patternColorPixel(s.color());
        p.renderWithColor(left,float(phase),0,color);
        if(p.mirrors && left.count==right.count) {
            for(size_t i=0;i<left.count;++i) right.pixels[i]=left.pixels[i];
        } else p.renderWithColor(right,float(phase),1,color);
        bool cycleStarted=false;
        for(unsigned wing=0;wing<(p.mirrors ? 1u : 2u);++wing) {
            const float marker=p.cycleMarker(float(phase),wing);
            if(marker>=0 && marker!=previousCycles[wing] &&
               (reportInitialCycle || previousCycles[wing]>=0)) cycleStarted=true;
            previousCycles[wing]=marker;
        }
        return cycleStarted && !resumedFromAdjust;
    }
};
}
