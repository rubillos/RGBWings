#pragma once
#include "WingStripConfig.h"
#include "Patterns.h"
#include <array>
#include <algorithm>
#include <cstring>

namespace Wings {
static_assert(patternIDLimit==48,"Update the cycle command and State mask when adding pattern IDs");
struct State {
    uint16_t patternID=static_cast<uint16_t>(PatternID::Wobble);
    uint8_t brightness=64;
    uint16_t speed=100;
    uint32_t restart=0;
    uint16_t bootPatternID=patternID;
    bool cycling=false, cycleConfigured=false, cycleNeedsStart=false;
    uint16_t cycleSeconds=30;
    uint64_t markedPatterns=0;
    std::array<uint8_t,patternIDLimit> cycleSpeeds=[] {
        std::array<uint8_t,patternIDLimit> speeds{}; speeds.fill(100); return speeds;
    }();
    uint32_t cycleStartedAt=0, cycleLastChangeAt=0;
    bool cycleChangePending=false;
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

    std::array<uint8_t,38> bytes() const {
        const uint16_t selectedColor=color();
        return {5,uint8_t(adjusting || pattern(patternID).mirrors?0:1),uint8_t(patternID),uint8_t(patternID>>8),
                brightness,uint8_t(speed),uint8_t(speed>>8),uint8_t(patternID),uint8_t(patternID>>8),
                brightness,uint8_t(speed),uint8_t(speed>>8),uint8_t(adjusting),
                uint8_t(pixelIndex),uint8_t(pixelIndex>>8),dotColor,uint8_t(pixelCount),uint8_t(pixelCount>>8),brightnessLimitPercent,
                uint8_t(leftAverageMA),uint8_t(leftAverageMA>>8),uint8_t(rightAverageMA),uint8_t(rightAverageMA>>8),
                uint8_t(currentLimitMA),uint8_t(currentLimitMA>>8),uint8_t(rightCurrentLimitMA),uint8_t(rightCurrentLimitMA>>8),
                uint8_t(selectedColor),uint8_t(selectedColor>>8),
                uint8_t(unsigned(cycling) | unsigned(cycleConfigured)<<1),uint8_t(cycleSeconds),uint8_t(cycleSeconds>>8),
                uint8_t(markedPatterns),uint8_t(markedPatterns>>8),uint8_t(markedPatterns>>16),
                uint8_t(markedPatterns>>24),uint8_t(markedPatterns>>32),uint8_t(markedPatterns>>40)};
    }
    static bool listBefore(uint16_t first,uint16_t second) {
        auto group=[](uint16_t id) { return id==30?1:id==12?2:id==0?3:0; };
        if(group(first)!=group(second)) return group(first)<group(second);
        return std::strcmp(pattern(first).name,pattern(second).name)<0;
    }
    uint16_t nextMarked(uint16_t after,bool first=false) const {
        uint16_t earliest=UINT16_MAX, following=UINT16_MAX;
        for(uint16_t id=0;id<patternIDLimit;++id) {
            if(!(markedPatterns & (uint64_t(1)<<id))) continue;
            if(earliest==UINT16_MAX || listBefore(id,earliest)) earliest=id;
            if(!first && listBefore(after,id) && (following==UINT16_MAX || listBefore(id,following))) following=id;
        }
        return following==UINT16_MAX ? earliest : following;
    }
    bool advanceCycle(uint32_t now) {
        if(!cycling) { cycleChangePending=false; return false; }
        if(cycleChangePending) {
            if(uint32_t(now-cycleLastChangeAt)<10000000u) return false;
            cycleChangePending=false;
        }
        if(!cycleNeedsStart && (markedPatterns & (uint64_t(1)<<patternID)) &&
           uint32_t(now-cycleStartedAt)<uint32_t(cycleSeconds)*1000000u) return false;
        const auto next=nextMarked(patternID,cycleNeedsStart);
        const bool changed=cycleNeedsStart || next!=patternID;
        cycleNeedsStart=false;
        cycleStartedAt=now;
        if(changed) { patternID=next; speed=cycleSpeeds[next]; adjusting=false; ++restart; }
        return changed;
    }
    // Keep the current pattern visible for ten seconds after each app change.
    void noteCycleChange(uint8_t command,uint32_t now,bool wasCycling) {
        if(wasCycling && cycling && (command==2 || command==3 || command==6 || command==8)) {
            cycleLastChangeAt=now;
            cycleChangePending=true;
        }
    }
    // Caller rejects <3-byte headers; no sequence/command exists to correlate.
    uint8_t apply(const uint8_t* d,size_t size) {
        if(size<4) return 3;
        uint8_t cmd=d[2];
        if(cmd>=1 && cmd<=3 && size!=(cmd==2?5:6)) return 3;
        if((cmd==5 || cmd==6) && size!=8) return 3;
        if(cmd==7 && size!=4) return 3;
        if(cmd==8 && size!=61) return 3;
        if(d[0]!=5) return 1;
        if(cmd<1 || cmd==4 || cmd>8) return 2;
        if(d[3]!=0) return 4;
        if(cmd==7) return 0; // The controller handles the fuel-gauge writes.
        if(cmd==8) {
            const uint16_t seconds=uint16_t(d[5]) | uint16_t(d[6])<<8;
            uint64_t mask=0;
            for(unsigned byte=0;byte<6;++byte) mask |= uint64_t(d[7+byte])<<(byte*8);
            if(d[4]>1 || seconds<30 || seconds>180 || (d[4] && !mask)) return 5;
            for(unsigned id=0;id<patternIDLimit;++id) {
                if((mask & (uint64_t(1)<<id)) && !isSelectablePattern(id)) return 6;
                if(d[13+id]<10 || d[13+id]>200) return 5;
            }
            cycleNeedsStart=d[4] && !cycling;
            cycling=d[4]; cycleConfigured=true; cycleSeconds=seconds; markedPatterns=mask;
            std::copy(d+13,d+61,cycleSpeeds.begin());
            if(cycling) { adjusting=false; speed=cycleSpeeds[patternID]; }
            return 0;
        }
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
            if(adjusting) cycling=false;
            return 0;
        }
        uint16_t value=d[4];
        if(cmd!=2) value |= uint16_t(d[5])<<8;
        if(cmd==1 && !isSelectablePattern(value)) return 6;
        if(cmd==3 && (value<10 || value>200 || !pattern(patternID).hasSpeed)) return 5;
        if(cmd==1) {patternID=value; bootPatternID=value; cycling=false; adjusting=false; ++restart;}
        if(cmd==2) brightness=uint8_t(value);
        if(cmd==3) {speed=value; cycleSpeeds[patternID]=uint8_t(value);}
        return 0;
    }
};
struct Engine {
    static constexpr uint32_t fadeMicros=300000;
    enum class Transition { None, FadeOut, FadeIn };
    Transition transition=Transition::None;
    State displayedState;
    bool hasFrame=false, incomingSelectedByCommand=false;
    uint32_t requestedRestart=UINT32_MAX, fadeStartedAt=0, incomingRequestedAt=0;
    uint16_t requestedPatternID=UINT16_MAX;
    float fadeLevel=1, fadeOutStartLevel=1;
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
        // Boot and the mapping override remain immediate. All normal pattern
        // changes share this real-time transition, including autonomous cycling.
        if(!hasFrame || s.adjusting || wasAdjusting) {
            hasFrame=true;
            transition=Transition::None;
            fadeLevel=1;
            requestedRestart=s.restart;
            requestedPatternID=s.patternID;
            displayedState=s;
            return renderPattern(s,left,right,now,selectedByCommand,motion);
        }
        if(requestedRestart!=s.restart || requestedPatternID!=s.patternID) {
            requestedRestart=s.restart;
            requestedPatternID=s.patternID;
            incomingSelectedByCommand=selectedByCommand;
            incomingRequestedAt=now;
            if(displayedState.patternID!=s.patternID || transition!=Transition::None) {
                // During fade-out, replace the destination without extending the
                // fade. Interrupting fade-in starts from the visible light level.
                if(transition!=Transition::FadeOut) {
                    transition=Transition::FadeOut;
                    fadeStartedAt=now;
                    fadeOutStartLevel=fadeLevel;
                }
            }
        }
        if(transition==Transition::FadeOut && uint32_t(now-fadeStartedAt)>=fadeMicros) {
            transition=Transition::FadeIn;
            fadeStartedAt+=fadeMicros;
        }
        if(transition==Transition::FadeIn && uint32_t(now-fadeStartedAt)>=fadeMicros)
            transition=Transition::None;
        if(transition!=Transition::FadeOut) displayedState=s;
        else displayedState.brightness=s.brightness; // Requested brightness stays global.
        const bool cycleStarted=renderPattern(displayedState,left,right,now,
            transition==Transition::FadeOut ? false : incomingSelectedByCommand,motion,
            transition==Transition::FadeOut ? 0 : uint32_t(now-incomingRequestedAt));
        const float progress=std::min(1.0f,float(uint32_t(now-fadeStartedAt))/fadeMicros);
        fadeLevel=transition==Transition::FadeOut ? fadeOutStartLevel*(1-progress)
            : transition==Transition::FadeIn ? progress : 1;
        if(fadeLevel<1) {
            // Fade in LED drive space, including patterns that bypass requested
            // brightness. Current limiting is still applied afterward.
            for(auto* canvas : {&left,&right}) for(size_t index=0;index<canvas->count;++index) {
                auto pixel=canvas->pixels[index].corrected(canvas->gamma);
                for(auto& channel : pixel.col) channel=uint8_t(channel*fadeLevel);
                canvas->pixels[index]=pixel;
            }
        }
        return cycleStarted;
    }
    bool renderPattern(const State& s, RGBWCanvas& left, RGBWCanvas& right,uint32_t now,
                       bool selectedByCommand=false,const MotionInput& motion={},uint32_t flashStartupElapsed=0) {
        const bool restarted=restart!=s.restart;
        const float realDelta=restarted?0:std::min(0.05f,uint32_t(now-lastMicros)*1e-6f);
        const float simulationDelta=realDelta*previousSpeed/100;
        if(restarted) {
            phase=0; restart=s.restart; flashStartupRemaining=500000-std::min<uint32_t>(500000,flashStartupElapsed);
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
