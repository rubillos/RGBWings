#include "Patterns.h"
#include "WingStripConfig.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <vector>
#include <array>

namespace Wings {
RGBWPixel patternColorPixel(uint16_t value) {
    if(value<360) return RGBWPixel::fromHSV(value,1,1);
    if(!validPatternColor(value)) return colorBlack;
    return RGBWPixel(value&1?255:0,value&2?255:0,value&4?255:0,value&8?255:0);
}
float Pattern::cycleMarker(float seconds, unsigned) const {
    return cycleSeconds>0 ? std::floor(seconds/cycleSeconds) : -1;
}
namespace {
struct Solid : Pattern {
    RGBWPixel color;
    Solid(PatternID id, const char* name, RGBWPixel c) : Pattern(id,name,true,false), color(c) {}
    void render(RGBWCanvas& c, float, unsigned) const override { c.setPixelRange(color); }
};
struct ColorPattern : Pattern {
    using Pattern::Pattern;
    void render(RGBWCanvas& canvas,float seconds,unsigned wing) const override {
        renderWithColor(canvas,seconds,wing,patternColorPixel(defaultColor));
    }
    void renderWithColor(RGBWCanvas&,float,unsigned,RGBWPixel) const override = 0;
};
RGBWPixel scaled(RGBWPixel pixel,float level) {
    level=std::clamp(level,0.0f,1.0f);
    return RGBWPixel(uint8_t(pixel.r*level),uint8_t(pixel.g*level),
                     uint8_t(pixel.b*level),uint8_t(pixel.w*level));
}
struct Color : ColorPattern {
    Color() : ColorPattern(PatternID::Color,"Color",true,false,0,patternColorChannels|8) {}
    void renderWithColor(RGBWCanvas& canvas,float,unsigned,RGBWPixel color) const override {
        canvas.setPixelRange(color);
    }
};
struct Breathing : ColorPattern {
    Breathing() : ColorPattern(PatternID::Breathe,"Breathe",true,true,5,120) {}
    void renderWithColor(RGBWCanvas& canvas,float seconds,unsigned,RGBWPixel color) const override {
        const float level=0.5f-0.5f*std::cos(seconds*6.2831853f/cycleSeconds);
        canvas.setPixelRange(scaled(color,level));
    }
};
float softSpot(float distance,float radius) {
    return std::max(0.0f,1.0f-std::abs(distance)/radius);
}
float span(float u);
float tideHeight(float u,bool horizontal=false);
struct PixelGeometry {
    float position, span, height, circleHeight, tideHeight, radialPhase, noiseX;
    float pointEdgeWeights[2], curtainHeightSin, curtainHeightCos;
    float curtainHueSin[2], curtainHueCos[2];
};
// Both wings use the same strip geometry. Rebuild only when the LED count
// changes; ordinary frames allocate nothing and avoid static trig/segment walks.
const std::vector<PixelGeometry>& geometry(size_t count) {
    static std::vector<PixelGeometry> pixels;
    if(pixels.size()!=count) {
        pixels.resize(count);
        for(size_t index=0;index<count;++index) {
            auto& pixel=pixels[index];
            pixel.position=(float(index)+0.5f)/count;
            pixel.span=span(pixel.position);
            pixel.height=pixel.position<stripTip ? 0.35f+0.65f*pixel.span : 0.85f*pixel.span;
            pixel.circleHeight=std::sin(pixel.position*6.2831853f);
            pixel.tideHeight=tideHeight(pixel.position);
            pixel.noiseX=tideHeight(pixel.position,true)-0.111f;
            pixel.pointEdgeWeights[0]=softSpot(pixel.position-0.15f,0.3f);
            pixel.pointEdgeWeights[1]=softSpot(pixel.position-0.75f,0.3f);
            pixel.curtainHeightSin=std::sin(pixel.height*3);
            pixel.curtainHeightCos=std::cos(pixel.height*3);
            for(unsigned wing=0;wing<2;++wing) {
                const float phase=(wing?1:-1)*pixel.span*3+pixel.height*2;
                pixel.curtainHueSin[wing]=std::sin(phase);
                pixel.curtainHueCos[wing]=std::cos(phase);
            }
            pixel.radialPhase=std::sqrt(pixel.span*pixel.span+pixel.height*pixel.height)*16;
        }
    }
    return pixels;
}
float square(float value) { return value*value; }
float fifthPower(float value) { return square(square(value))*value; }
struct Rainbow : Pattern {
    Rainbow() : Pattern(PatternID::Rainbow,"Rainbow",true,true,3) {}
    void render(RGBWCanvas& c, float t, unsigned) const override {
        constexpr RGBWPixel palette[]={colorRed,colorOrange,colorYellow,colorGreen,colorCyan,colorBlue,colorPurple};
        constexpr size_t colors=sizeof(palette)/sizeof(palette[0]);
        for(size_t i=0;i<c.count;++i) {
            float position=std::fmod(float(i)/c.count+t/cycleSeconds,1.0f)*colors;
            size_t first=size_t(position);
            float blend=position-first;
            const auto& a=palette[first]; const auto& b=palette[(first+1)%colors];
            RGBWPixel pixel;
            for(size_t channel=0;channel<4;++channel)
                pixel.col[channel]=uint8_t(a.col[channel]*(1-blend)+b.col[channel]*blend+0.5f);
            c.setPixel(pixel,i);
        }
    }
};
struct Wobble : ColorPattern {
    Wobble() : ColorPattern(PatternID::Wobble,"Wobble",false,true,0,patternColorChannels|8) {}
    struct Motion {
        bool initialized=false;
        uint32_t randomState=1;
        float cycleStart=0, period=5, amplitude=0.1f, nextAmplitude=0.1f;
        float randomUnit() {
            randomState^=randomState<<13;
            randomState^=randomState>>17;
            randomState^=randomState<<5;
            return float(randomState & 0xffffff)/16777215.0f;
        }
        float offset(float seconds,unsigned wing) {
            if(!initialized || seconds<cycleStart) {
                initialized=true;
                randomState=0x9e3779b9u ^ (0x85ebca6bu*(wing+1));
                cycleStart=seconds;
                period=5.0f+2.5f*randomUnit();
                amplitude=0.1f+0.1f*randomUnit();
                nextAmplitude=0.1f+0.1f*randomUnit();
            }
            while(seconds-cycleStart>=period) {
                cycleStart+=period;
                amplitude=nextAmplitude;
                period=5.0f+2.5f*randomUnit();
                nextAmplitude=0.1f+0.1f*randomUnit();
            }
            const float phase=(seconds-cycleStart)/period;
            const float blend=phase*phase*(3-2*phase);
            const float envelope=amplitude+(nextAmplitude-amplitude)*blend;
            return envelope*std::cos(phase*6.2831853f);
        }
    };
    mutable Motion motions[2];
    float cycleMarker(float, unsigned wing) const override { return motions[wing%2].cycleStart; }
    static float intensity(float phase) {
        phase-=std::floor(phase);
        if(phase<0.33f) return phase/0.33f;
        if(phase<=0.67f) return 1;
        return (1-phase)/0.33f;
    }
    void renderWithColor(RGBWCanvas& canvas,float seconds,unsigned wing,RGBWPixel color) const override {
        // Independent random cycles; smoothly blend amplitudes to avoid jumps.
        // Controller simulation time already incorporates the speed setting.
        const float offset=motions[wing%2].offset(seconds,wing%2);
        for(size_t index=0;index<canvas.count;++index) {
            const float position=(float(index)+0.5f)/canvas.count;
            constexpr unsigned segmentCount=12;
            const float level=intensity((position-offset)*segmentCount);
            canvas.setPixel(RGBWPixel(uint8_t(color.r*level+0.5f),uint8_t(color.g*level+0.5f),
                                      uint8_t(color.b*level+0.5f),uint8_t(color.w*level+0.5f)),index);
        }
    }
};
struct Wave : ColorPattern {
    Wave() : ColorPattern(PatternID::Wave,"Wave",true,true,4,240) {}
    void renderWithColor(RGBWCanvas& c, float t, unsigned, RGBWPixel selectedColor) const override {
        const auto& coordinates=geometry(c.count);
        const float level=1.1f-std::fmod(t/cycleSeconds,1.0f)*1.3f;
        for(size_t i=0;i<c.count;++i) {
            float intensity=softSpot(coordinates[i].tideHeight-level,0.18f);
            c.setPixel(scaled(selectedColor,intensity),i);
        }
    }
};
uint32_t hash(uint32_t x) { x ^= x>>16; x *= 0x7feb352d; x ^= x>>15; x *= 0x846ca68b; return x^(x>>16); }
#include "FastLEDEffects.h"
struct Boing : ColorPattern {
    Boing() : ColorPattern(PatternID::Boing,"Boing",false,true,0,patternColorChannels|8) {}
    struct Motion {
        bool initialized=false, compressing=false;
        unsigned bounce=0;
        int direction=1;
        float phaseStart=0, origin=stripTip-0.1f, velocity=0.45f;
        float duration=0, compressionDuration=0, reboundVelocity=0, barStart=0, barLength=0.2f;
        float speed(unsigned wing) const {
            return 0.76f+0.28f*float(hash(0xb019u+wing*104729+bounce*7919)%10001)/10000;
        }
        void update(float seconds,unsigned wing) {
            if(!initialized || seconds<phaseStart) {
                *this=Motion{};
                initialized=true;
                phaseStart=seconds;
                velocity=speed(wing);
                duration=(0.8f-origin)/velocity;
            }
            while(seconds-phaseStart>=duration) {
                phaseStart+=duration;
                if(compressing) {
                    compressing=false;
                    direction=-direction;
                    velocity=reboundVelocity;
                    origin=direction>0?0:0.8f;
                    duration=0.8f/velocity;
                } else {
                    compressing=true;
                    ++bounce;
                    reboundVelocity=speed(wing);
                    // The center travels 7.5% farther while the leading edge
                    // stays at the endpoint. Quarter-sine motion matches the
                    // incoming/outgoing speed and stops at peak compression.
                    compressionDuration=1.57079633f*0.075f/velocity;
                    duration=compressionDuration+1.57079633f*0.075f/reboundVelocity;
                }
            }
            const float elapsed=seconds-phaseStart;
            barLength=0.2f;
            if(compressing) {
                const float squash=elapsed<compressionDuration
                    ? std::sin(elapsed/compressionDuration*1.57079633f)
                    : std::cos((elapsed-compressionDuration)/
                               (duration-compressionDuration)*1.57079633f);
                barLength*=1-0.75f*squash;
                barStart=direction>0?1-barLength:0;
            } else {
                barStart=origin+direction*velocity*elapsed;
            }
        }
    };
    mutable Motion motions[2];
    float cycleMarker(float, unsigned wing) const override { return float(motions[wing%2].bounce); }
    void renderWithColor(RGBWCanvas& canvas,float seconds,unsigned wing,RGBWPixel color) const override {
        auto& motion=motions[wing%2];
        motion.update(seconds,wing%2);
        const float first=motion.barStart*canvas.count;
        const float last=(motion.barStart+motion.barLength)*canvas.count;
        for(size_t index=0;index<canvas.count;++index) {
            const float coverage=std::clamp(std::min(float(index+1),last)-
                                            std::max(float(index),first),0.0f,1.0f);
            RGBWPixel output;
            for(unsigned channel=0;channel<4;++channel)
                output.col[channel]=uint8_t(color.col[channel]*coverage+0.5f);
            canvas.setPixel(output,index);
        }
    }
};
struct Fire : Pattern {
    Fire() : Pattern(PatternID::Fire,"Fire",false,true) {}
    void render(RGBWCanvas& c,float t,unsigned wing) const override {
        const float surges[]={0.5f+0.5f*std::sin(t*2.3f+wing*3.4f),
                              0.5f+0.5f*std::sin(t*2.3f+wing*3.4f+1.7f)};
        for(size_t i=0;i<c.count;++i) {
            // Each strip end is a flame origin. Increasing elevation follows
            // either edge inward toward the tip, independently on each wing.
            const float stripPosition=c.count>1 ? float(i)/(c.count-1) : 0;
            const float elevation=span(stripPosition);
            const bool upper=i<stripBoundary(1,c.count);
            float edgePhase=upper ? 0.0f : 1.7f;
            float flicker=0.5f+0.5f*std::sin(elevation*12-t*7+wing*2.1f+edgePhase);
            float surge=surges[upper?0:1];
            // Start red at the roots; rising detail gains orange/yellow and
            // occasional white toward the tip instead of whitening the roots.
            float heat=std::clamp(0.25f+elevation*(0.35f+0.35f*surge+0.15f*flicker),0.0f,1.0f);
            constexpr RGBWPixel palette[]={colorBlack,colorRed,RGBWPixel(255,70,0),
                                           RGBWPixel(255,230,0),colorWhiteRGBW};
            float position=heat*4;
            size_t first=std::min(size_t(position),size_t(3));
            float fraction=position-first;
            RGBWPixel color;
            for(size_t channel=0;channel<4;++channel)
                color.col[channel]=uint8_t(palette[first].col[channel]*(1-fraction)+palette[first+1].col[channel]*fraction);
            c.setPixel(color,i);
        }
    }
};
// Adapted from Mark Kriegsman's Fire2012.
// Each strip edge has its own heat cells and random stream; no FastLED delays.
struct Campfire : Pattern {
    struct Simulation {
        std::vector<uint8_t> heat;
        uint32_t random[2]{},tick=0;
        float lastTime=0;
        bool initialized=false;
        uint32_t next(unsigned side) {
            auto& x=random[side];
            x^=x<<13; x^=x>>17; x^=x<<5;
            return x;
        }
        void reset(size_t count,unsigned wing) {
            heat.assign(count,0);
            for(unsigned side=0;side<2;++side) random[side]=hash(1+wing*2+side);
            tick=0; initialized=true;
        }
        void step() {
            size_t offset=0;
            for(unsigned side=0;side<2;++side) {
                const size_t upperCount=stripBoundary(1,heat.size());
                size_t count=side==0 ? upperCount : heat.size()-upperCount;
                if(!count) continue;
                auto* cells=heat.data()+offset;
                for(size_t i=0;i<count;++i) {
                    unsigned cooling=next(side)%(550/count+2);
                    cells[i]=uint8_t(cells[i]>cooling ? cells[i]-cooling : 0);
                }
                for(size_t k=count;k-->2;)
                    cells[k]=(unsigned(cells[k-1])+2*unsigned(cells[k-2]))/3;
                if(next(side)%256<120) {
                    size_t y=next(side)%std::min(size_t(7),count);
                    cells[y]=uint8_t(std::min<uint32_t>(255,unsigned(cells[y])+160+next(side)%95));
                }
                offset+=count;
            }
        }
    };
    mutable Simulation simulations[2];
    Campfire() : Pattern(PatternID::Campfire,"Campfire",false,true) {}
    void render(RGBWCanvas& c,float t,unsigned wing) const override {
        auto& sim=simulations[wing%2];
        if(!sim.initialized || sim.heat.size()!=c.count || t<sim.lastTime || t==0)
            sim.reset(c.count,wing);
        uint32_t tick=uint32_t(t*60);
        // Limit catch-up after Adjust or a stalled frame to keep BLE responsive.
        unsigned steps=std::min(uint32_t(8),tick-sim.tick);
        for(unsigned step=0;step<steps;++step) sim.step();
        sim.tick=tick; sim.lastTime=t;
        const size_t upperCount=stripBoundary(1,c.count);
        for(size_t i=0;i<c.count;++i) {
            unsigned temperature=(unsigned(sim.heat[i])*191)/255;
            uint8_t ramp=(temperature&63)<<2;
            RGBWPixel color;
            if(temperature>128) color=RGBWPixel(255-ramp,255-ramp,0,ramp);
            else if(temperature>64) color=RGBWPixel(255,ramp,0);
            else color=RGBWPixel(ramp,0,0);
            // Roots at index 0 and the final index; diffusion meets at the tip.
            size_t pixel=i<upperCount ? i : c.count-1-(i-upperCount);
            c.setPixel(color,pixel);
        }
    }
};
struct Sparkles : ColorPattern {
    Sparkles() : ColorPattern(PatternID::Sparkles,"Sparkles",false,true,0,patternColorChannels|8) {}
    void renderWithColor(RGBWCanvas& c,float t,unsigned wing,RGBWPixel color) const override {
        c.clear();
        // Independent schedules allow multiple overlapping sparkles per wing.
        struct Schedule {
            float starts[128]{},period=0;
            explicit Schedule(unsigned wing) {
                for(unsigned event=0;event<128;++event) {
                    starts[event]=period;
                    period+=0.075f+0.175f*float(hash(event+wing*104729+701)%10001)/10000;
                }
            }
        };
        static const Schedule schedules[]={Schedule(0),Schedule(1)};
        const auto& schedule=schedules[wing%2];
        const float cycle=std::floor(t/schedule.period);
        const float localTime=std::fmod(t,schedule.period);
        for(unsigned event=0;event<128;++event) {
            float life=localTime-schedule.starts[event];
            if(life<0) {
                if(cycle==0) continue;
                life+=schedule.period;
            }
            if(life>=0.8f) continue;
            float envelope=life<0.08f ? life/0.08f : (0.8f-life)/0.72f;
            uint32_t seed=hash(uint32_t(event)+wing*104729+17);
            float center=float(seed%10000)/10000*c.count;
            float radius=4.0f*std::max(2.0f,c.count/40.0f);
            for(size_t i=0;i<c.count;++i) {
                float distance=std::abs(float(i)+0.5f-center);
                distance=std::min(distance,float(c.count)-distance);
                uint8_t value=uint8_t(255*envelope*softSpot(distance,radius));
                for(unsigned channel=0;channel<4;++channel)
                    c.pixels[i].col[channel]=std::max(c.pixels[i].col[channel],
                        uint8_t(unsigned(color.col[channel])*value/255));
            }
        }
    }
};
struct Flash : ColorPattern {
    Flash() : ColorPattern(PatternID::Flash,"Flash",true,true,0,patternColorChannels|8) {}
    // A bounded, seeded schedule keeps mirrored rendering independent of
    // call order and handles skipped frames without catch-up work.
    struct Schedule {
        float starts[64]{},period=0;
        Schedule() {
            for(unsigned i=0;i<64;++i) {
                period+=0.3f+float(hash(i+93)%701)/1000;
                starts[i]=period;
            }
            const float firstStart=starts[0];
            for(auto& start:starts) start-=firstStart;
        }
    };
    static const Schedule& timing() {
        static const Schedule schedule;
        return schedule;
    }
    float cycleMarker(float seconds, unsigned) const override {
        const auto& schedule=timing();
        float count=0;
        for(float start:schedule.starts) {
            if(seconds>=start) count+=1+std::floor((seconds-start)/schedule.period);
        }
        return count;
    }
    void renderWithColor(RGBWCanvas& c,float t,unsigned,RGBWPixel color) const override {
        c.clear();
        const auto& schedule=timing();
        for(float start:schedule.starts) {
            if(t<start) continue;
            float elapsed=std::fmod(t-start,schedule.period);
            if(elapsed>0.65f) continue;
            float progress=elapsed/0.65f;
            // Paired pulses travel from tip to roots. Closely spaced pulses
            // overlap without truncating the preceding full-intensity flash.
            float centers[]={c.count*stripTip*(1-progress),
                             c.count*(stripTip+(1-stripTip)*progress)};
            for(size_t i=0;i<c.count;++i) {
                float radius=std::max(2.0f,c.count/35.0f);
                float distance=std::min(std::abs(float(i)+0.5f-centers[0]),
                                        std::abs(float(i)+0.5f-centers[1]));
                float glow=std::clamp(radius-distance,0.0f,1.0f);
                RGBWPixel output=scaled(color,glow);
                for(unsigned channel=0;channel<4;++channel)
                    output.col[channel]=std::max(c.pixels[i].col[channel],output.col[channel]);
                c.setPixel(output,i);
            }
        }
    }
};
struct ZigZag : Pattern {
    struct Flight {
        bool initialized=false;
        uint32_t cycle=0;
        float startTime=0,lastTime=0,origin=0,velocity=0,reverseAt=0,duration=0;
        RGBWPixel color;
        void begin(float time,unsigned wing,uint32_t number) {
            initialized=true; cycle=number; startTime=time;
            uint32_t seed=hash(number*7919+wing*104729+41);
            origin=0.25f+0.5f*float(seed%10001)/10000;
            reverseAt=0.05f+float(hash(seed+1)%251)/1000;
            bool forward=(hash(seed+2)&1)!=0;
            float distance=forward?1-origin:origin;
            // Reach near the edge before reversing, rather than exiting before
            // the requested reversal. Speed control scales the pattern clock.
            float magnitude=distance/(reverseAt+0.02f);
            velocity=forward?magnitude:-magnitude;
            float turn=origin+velocity*reverseAt;
            duration=reverseAt+(forward?turn:1-turn)/magnitude;
            color=RGBWPixel::fromHSV(float(hash(seed+3)%360),1,1);
        }
    };
    mutable Flight flights[2];
    float cycleMarker(float, unsigned wing) const override { return float(flights[wing%2].cycle); }
    ZigZag() : Pattern(PatternID::ZigZag,"Zig Zag",false,true) {}
    void render(RGBWCanvas& c,float t,unsigned wing) const override {
        auto& f=flights[wing%2];
        if(!f.initialized || t<f.lastTime || t==0) f.begin(t,wing,0);
        // Bound catch-up work after long pauses; ordinary frames advance once.
        for(int skipped=0;t-f.startTime>=f.duration && skipped<8;++skipped)
            f.begin(f.startTime+f.duration,wing,f.cycle+1);
        if(t-f.startTime>=f.duration) f.begin(t,wing,f.cycle+1);
        f.lastTime=t;
        float elapsed=t-f.startTime;
        float position=f.origin+f.velocity*(elapsed<=f.reverseAt?elapsed:2*f.reverseAt-elapsed);
        c.clear();
        c.setDot(f.color,position*c.count,3.0f*std::max(1.0f,c.count/72.0f));
    }
};
struct Flap : Pattern {
    Flap() : Pattern(PatternID::Flap,"Flap",true,true,3) {}
    void render(RGBWCanvas& c,float t,unsigned) const override {
        // Start/end meet at the side of the circle, not at its top.
        const auto& coordinates=geometry(c.count);
        float band=1.15f-2.3f*std::fmod(t/cycleSeconds,1.0f);
        for(size_t i=0;i<c.count;++i) {
            float y=coordinates[i].circleHeight;
            float glow=softSpot(y-band,0.25f);
            c.setPixel(RGBWPixel(0,uint8_t(140*glow),uint8_t(255*glow),uint8_t(70*glow)),i);
        }
    }
};
constexpr size_t featherCount=stripSegmentCount-1;
constexpr float chaseFadeSeconds=1.5f;
constexpr float chaseStepSeconds=chaseFadeSeconds*0.2f;
struct FeatherTest : Pattern {
    FeatherTest() : Pattern(PatternID::FeatherTest,"Feather Test",true,true,featherCount*0.5f) {}
    void render(RGBWCanvas& c,float t,unsigned) const override {
        const size_t segment=1+size_t(std::fmod(t*2,float(featherCount)));
        const size_t first=stripBoundary(segment,c.count);
        c.clear();
        c.setPixelRange(colorWhiteW,first,stripBoundary(segment+1,c.count)-first);
    }
};
// Each lit edge has its own solid color for checking strip alignment.
struct Align : Pattern {
    Align() : Pattern(PatternID::Align,"Align",true,false) {}
    void render(RGBWCanvas& c,float,unsigned) const override {
        for(size_t segment=0;segment<stripSegmentCount;++segment) {
            const size_t first=stripBoundary(segment,c.count);
            const auto color=segment==0?colorWhiteW:
                RGBWPixel::fromHSV(std::fmod(float(segment-1)*137.508f,360.0f),1,1);
            c.setPixelRange(color,first,stripBoundary(segment+1,c.count)-first);
        }
        // Project the first feather's notch onto the modeled upper edge.
        constexpr auto upperEdge = stripSegments[0];
        constexpr auto firstNotch = stripSegments[1].end;
        constexpr float upperX = upperEdge.end.x - upperEdge.start.x;
        constexpr float upperY = upperEdge.end.y - upperEdge.start.y;
        constexpr float notchPosition =
            ((firstNotch.x - upperEdge.start.x) * upperX +
             (firstNotch.y - upperEdge.start.y) * upperY) / (upperX * upperX + upperY * upperY);
        const size_t upperEnd = stripBoundary(1,c.count);
        const size_t dimStart = size_t(std::lround(notchPosition * upperEnd));
        c.setPixelRange(RGBWPixel(0,0,0,77),dimStart,upperEnd-dimStart);
    }
};
// Approximate span uses the measured tip and the two strip ends.
float span(float u) { return u<stripTip?u/stripTip:(1-u)/(1-stripTip); }
float unit(float v) { return v-std::floor(v); }
constexpr float tideBlendWidth = 0.15f;
struct TideHeightBounds {
    float bottom, top;
};
constexpr auto tideHeightBounds = [] {
    float bottom = stripSegments[0].start.y;
    float top = bottom;
    for (const auto& segment : stripSegments) {
        bottom = std::min({bottom, segment.start.y, segment.end.y});
        top = std::max({top, segment.start.y, segment.end.y});
    }
    return TideHeightBounds{bottom, top};
}();
float tideHeight(float position,bool horizontal) {
    const float pixel=std::clamp(position,0.0f,1.0f)*num_leds_per_strip;
    for(size_t segment=0;segment<stripSegmentCount;++segment) {
        const float end=stripBoundary(segment+1,num_leds_per_strip);
        if(pixel<end || segment+1==stripSegmentCount) {
            const auto& edge=stripSegments[segment];
            const float fraction=(pixel-edge.firstPixel)/(end-edge.firstPixel);
            const float first=horizontal?edge.start.x:edge.start.y;
            const float last=horizontal?edge.end.x:edge.end.y;
            return first+(last-first)*fraction;
        }
    }
    return 0;
}
RGBWPixel pendulumPalette(float phase) {
    constexpr RGBWPixel palette[]={colorRed,colorOrange,colorYellow,colorGreen,
                                   colorCyan,colorBlue,colorPurple,colorWhiteW};
    const float position=unit(phase)*std::size(palette);
    const unsigned first=unsigned(position);
    const float blend=position-first;
    RGBWPixel color;
    for(unsigned channel=0;channel<4;++channel)
        color.col[channel]=uint8_t(palette[first].col[channel]*(1-blend)+
            palette[(first+1)%std::size(palette)].col[channel]*blend);
    return color;
}
// Single-octave gradient noise: eight lattice corners, quintic interpolation.
float perlin(float horizontal,float vertical,float time) {
    const int latticeX=int(std::floor(horizontal)), latticeY=int(std::floor(vertical)), latticeZ=int(std::floor(time));
    const float fractionX=horizontal-latticeX, fractionY=vertical-latticeY, fractionZ=time-latticeZ;
    auto fade=[](float value) { return value*value*value*(value*(value*6-15)+10); };
    auto blend=[](float first,float second,float amount) { return first+(second-first)*amount; };
    float planes[2];
    for(unsigned depth=0;depth<2;++depth) {
        float rows[2];
        for(unsigned row=0;row<2;++row) {
            float corners[2];
            for(unsigned column=0;column<2;++column) {
                const unsigned gradient=hash(uint32_t(latticeX+int(column))*73856093u ^
                    uint32_t(latticeY+int(row))*19349663u ^ uint32_t(latticeZ+int(depth))*83492791u)&15;
                const float offsetX=fractionX-column,offsetY=fractionY-row,offsetZ=fractionZ-depth;
                const float first=gradient<8?offsetX:offsetY;
                const float second=gradient<4?offsetY:((gradient==12 || gradient==14)?offsetX:offsetZ);
                corners[column]=((gradient&1)?-first:first)+((gradient&2)?-second:second);
            }
            rows[row]=blend(corners[0],corners[1],fade(fractionX));
        }
        planes[depth]=blend(rows[0],rows[1],fade(fractionY));
    }
    return blend(planes[0],planes[1],fade(fractionZ));
}
#include "FlowFieldPattern.h"

struct AddedPattern : ColorPattern {
    mutable std::vector<float> starLevels;
    mutable float lightningStarts[4]={};
    mutable unsigned lightningEvent=0,lightningCount=0;
    mutable float lightningLastTime=0;
    static float lightningInterval(unsigned event) {
        return 0.3f+0.7f*float(hash(event+9001)%10001)/10000;
    }
    AddedPattern(PatternID id,const char* name,bool mirror,float cycleDuration=0,uint16_t startColor=noPatternColor)
        : ColorPattern(id,name,mirror,true,cycleDuration,startColor) {}
    float cycleMarker(float seconds, unsigned wing) const override {
        if(id==PatternID::Lightning) return lightningStarts[0];
        return Pattern::cycleMarker(seconds,wing);
    }
    void renderWithColor(RGBWCanvas& c,float t,unsigned wing,RGBWPixel selectedColor) const override {
        if(id==PatternID::FeatherChase) {
            // Chase root to tip, then the smooth upper edge. Fades overlap.
            const float hue=unit(t/20)*360;
            for(size_t step=0;step<stripSegmentCount;++step) {
                const size_t segment=featherCount-step;
                const size_t first=stripBoundary(segment,c.count);
                const float age=unit((t/chaseStepSeconds-step)/stripSegmentCount)
                    *stripSegmentCount*chaseStepSeconds;
                const float value=std::max(0.0f,1-age/chaseFadeSeconds);
                c.setPixelRange(RGBWPixel::fromHSV(hue,1,value),first,
                    stripBoundary(segment+1,c.count)-first);
            }
            return;
        }
        const auto& cachedCoordinates=geometry(c.count);
        float pointPaths[12],pointBrightness[12];
        unsigned pointEdges[12];
        if(id==PatternID::Rain || id==PatternID::Embers) {
            const bool rising=id==PatternID::Embers;
            for(unsigned point=0;point<12;++point) {
                const auto seed=hash(point+wing*101+73);
                const float phase=unit(t*(rising?0.18f:0.65f)+float(seed%1000)/1000);
                pointPaths[point]=rising?phase:1-phase;
                pointEdges[point]=(seed&1)?1:0;
                pointBrightness[point]=rising?1-phase*phase:1;
            }
        }
        if(id==PatternID::TwinkleConstellation) {
            // A star covers only 2.4% of the strip. Visit those LEDs instead of
            // testing all sixteen stars against every LED, preserving max blending.
            starLevels.resize(c.count);
            std::fill(starLevels.begin(),starLevels.end(),0.0f);
            for(unsigned star=0;star<16;++star) {
                const auto seed=hash(star+wing*101+301);
                const float center=float(seed%10000)/10000;
                const float pulse=0.5f+0.5f*std::sin(4.0f*t*(0.4f+star*0.03f)+seed%100);
                const float brightness=0.15f+0.85f*pulse*pulse*pulse;
                // Widen by one pixel to keep floating-point boundary rounding safe.
                const int first=std::max(0,int(std::floor((center-0.012f)*c.count-0.5f))-1);
                const int end=std::min(int(c.count),int(std::ceil((center+0.012f)*c.count-0.5f))+2);
                for(int index=first;index<end;++index)
                    starLevels[index]=std::max(starLevels[index],
                        softSpot(cachedCoordinates[index].position-center,0.012f)*brightness);
            }
            for(size_t index=0;index<c.count;++index)
                c.setPixel(scaled(selectedColor,starLevels[index]),index);
            return;
        }
        const float curtainTimeSin= id==PatternID::NorthernLights ? std::sin(t/3) : 0;
        const float curtainTimeCos= id==PatternID::NorthernLights ? std::cos(t/3) : 0;
        const float curtainHueSin= id==PatternID::NorthernLights ? std::sin(t/5) : 0;
        const float curtainHueCos= id==PatternID::NorthernLights ? std::cos(t/5) : 0;
        if(id==PatternID::Lightning) {
            if(!lightningCount || t<lightningLastTime) {
                lightningEvent=0; lightningCount=1; lightningStarts[0]=0;
            }
            // Share timing across wings and bound catch-up after a long pause.
            unsigned advanced=0;
            while(t-lightningStarts[0]>=lightningInterval(lightningEvent) && advanced<64) {
                float next=lightningStarts[0]+lightningInterval(lightningEvent);
                for(unsigned index=3;index>0;--index)
                    lightningStarts[index]=lightningStarts[index-1];
                lightningStarts[0]=next;
                ++lightningEvent;
                lightningCount=std::min(4u,lightningCount+1);
                ++advanced;
            }
            if(t-lightningStarts[0]>=lightningInterval(lightningEvent)) {
                lightningStarts[0]=t; lightningCount=1;
            }
            lightningLastTime=t;
        }
        struct Strike {
            bool active=false,upper=false;
            float age=0,radius=0,fade=0,head=0;
            RGBWPixel poolColor;
        };
        Strike strikes[4];
        if(id==PatternID::Lightning) {
            for(unsigned previous=0;previous<lightningCount;++previous) {
                auto& strike=strikes[previous];
                strike.age=t-lightningStarts[previous];
                const auto seed=hash(lightningEvent-previous+503);
                if(strike.age>=0.78f || wing%2!=(seed&1)) continue;
                strike.active=true;
                strike.upper=(hash(seed+1)&1)!=0;
                const float expansion=std::clamp(strike.age/0.12f,0.0f,1.0f);
                strike.radius=0.035f+0.105f*expansion;
                const float cooling=std::clamp((strike.age-0.06f)/0.14f,0.0f,1.0f);
                strike.fade=std::clamp(1-(strike.age-0.32f)/0.46f,0.0f,1.0f);
                strike.poolColor=RGBWPixel(uint8_t(80*(1-cooling)+180*cooling),
                    uint8_t(110*(1-cooling)),uint8_t(180*(1-cooling)),uint8_t(255*(1-cooling)));
                strike.head=(strike.age-0.08f)/0.18f;
            }
        }
        const auto& coordinates=geometry(c.count);
        constexpr float pi=3.14159265f;
        // Frame-wide values are computed only for the active effect.
        float phase=0, movingCenter=0, tideLevel=0, tideHalfCycle=0;
        RGBWPixel cometTrail,tideFirst,tideSecond,pendulumColor;
        bool tideRising=false;
        switch(id) {
        case PatternID::Comet: {
            const float white=0.5f+0.5f*std::sin(t*pi/9);
            cometTrail=RGBWPixel(uint8_t(40*(1-white)),uint8_t(130*(1-white)),
                                uint8_t(255*(1-white)),uint8_t(100+155*white));
            break;
        }
        case PatternID::Heartbeat:
        case PatternID::SplitAndRejoin: phase=std::fmod(t,cycleSeconds); break;
        case PatternID::PanoramaWave: movingCenter=-1.4f+2.8f*unit(t/cycleSeconds); break;
        case PatternID::Pendulum: {
            movingCenter=std::sin(t*1.3f);
            pendulumColor=pendulumPalette(t/cycleSeconds);
            break;
        }
        case PatternID::Horizon: movingCenter=0.5f+0.4f*std::sin(t/4); break;
        case PatternID::ColorTide: {
            const float sweep = t / (cycleSeconds * 0.5f);
            tideHalfCycle=std::floor(sweep);
            tideRising=std::fmod(tideHalfCycle,2.0f)==0;
            const float progress = sweep - tideHalfCycle;
            const float bottom = tideHeightBounds.bottom - tideBlendWidth * 0.5f;
            const float top = tideHeightBounds.top + tideBlendWidth * 0.5f;
            tideLevel = bottom + (top - bottom) * (tideRising ? progress : 1.0f - progress);
            tideFirst=RGBWPixel::fromHSV(tideHalfCycle*65,1,1);
            tideSecond=RGBWPixel::fromHSV((tideHalfCycle-1)*65+360,1,1);
            break;
        }
        default: break;
        }
        for(size_t i=0;i<c.count;++i) {
            const auto& coordinate=coordinates[i];
            float u=coordinate.position, r=coordinate.span, x=(wing?1:-1)*r;
            float y=coordinate.height;
            float v=0,hue=200; RGBWPixel color;
            switch(id) {
            case PatternID::Aurora: // Aurora: independently drifting ribbons.
                v=0.2f+0.8f*square(0.5f+0.5f*std::sin(u*15-t*0.7f+wing));
                hue=145+95*(0.5f+0.5f*std::sin(u*8+t*0.3f+wing)); break;
            case PatternID::Comet: { // Comet: continuous loop, tapered tail.
                float age=unit(t/cycleSeconds-u);
                // The tail tapers to zero over 40% of the loop.
                float tail=std::max(0.0f,1-age/0.4f); tail*=tail;
                // Give the head a distinct bright core spanning 0.06 of the loop.
                float head=softSpot(age,0.06f);
                // Slowly blend the blue trail into pure RGBW white and back.
                color=scaled(cometTrail,tail);
                for(unsigned k=0;k<4;++k)
                    color.col[k]=uint8_t(color.col[k]*(1-head)+RGBWPixel(40,130,255,255).col[k]*head);
                break;
            }
            case PatternID::Heartbeat: { // Two soft pulses travel from both roots to the tip.
                auto pulse=[&](float elapsed) {
                    if(elapsed<0) return 0.0f;
                    float center=-0.14f+3.0f*elapsed;
                    float distance=std::abs(r-center)/0.14f;
                    return distance<1?0.5f+0.5f*std::cos(distance*pi):0.0f;
                };
                v=std::max(pulse(phase),0.8f*pulse(phase-0.24f));
                c.setPixel(scaled(selectedColor,v),i);
                continue;
            }
            case PatternID::Embers: // Embers: seeded rising points, independent wings.
            case PatternID::Rain: { // Rain: seeded falling droplets and trails.
                for(unsigned point=0;point<12;++point) {
                    const float edgeWeight=coordinate.pointEdgeWeights[pointEdges[point]];
                    if(edgeWeight==0) continue;
                    float spot=softSpot(y-pointPaths[point], id==PatternID::Embers?0.14f:0.16f)*edgeWeight;
                    v=std::max(v,spot*pointBrightness[point]);
                }
                // Broader, stronger embers survive gamma correction and retain
                // their brightness longer before fading out near the tip.
                if(id==PatternID::Embers) v=std::min(1.0f,v*2.5f);
                color=id==PatternID::Embers
                    ? RGBWPixel(uint8_t(v*255),uint8_t((v*0.25f)*255),0)
                    : scaled(selectedColor,v);
                c.setPixel(color,i);
                continue;
            }
            case PatternID::Prism: { // Prism: broad color blocks, narrow white seams.
                float band=unit(u-t/cycleSeconds)*6; hue=std::floor(band)*60; v=0.85f;
                color=RGBWPixel::fromHSV(hue,1,v);
                // Shift the original LED-centered glow by blending adjacent samples.
                const float pixelsPerBand = float(c.count) / 6.0f;
                const float distance = std::abs(unit(band) - 0.5f) * pixelsPerBand;
                const float radius = 0.06f * pixelsPerBand;
                const float nearSample = std::floor(distance);
                const float nearLevel = softSpot(nearSample, radius);
                const float farLevel = softSpot(nearSample + 1.0f, radius);
                const float intensity = nearLevel + (farLevel - nearLevel) * (distance - nearSample);
                color.w = uint8_t(180 * intensity + 0.5f);
                break;
            }
            case PatternID::Lightning: { // Tip flash, then a fast burst down one physical edge.
              for(unsigned previous=0;previous<lightningCount;++previous) {
                const auto& strike=strikes[previous];
                if(!strike.active) continue;
                constexpr float tip=stripTip;
                float pool=softSpot(u-tip,strike.radius);
                auto poolOutput=scaled(strike.poolColor,pool*strike.fade);
                for(unsigned channel=0;channel<4;++channel)
                    color.col[channel]=std::max(color.col[channel],poolOutput.col[channel]);
                // The unequal measured edges meet at the tip. Map the selected
                // edge from tip (0) to root (1), keeping the burst off the other.
                float distance=strike.upper?(tip-u)/tip:(u-tip)/(1-tip);
                if(strike.age>=0.08f && distance>=0 && distance<=1) {
                    float offset=distance-strike.head;
                    float core=softSpot(offset,0.055f);
                    float tail=offset<=0?softSpot(offset,0.40f):0;
                    auto burstColor=scaled(RGBWPixel(0,35,255),tail);
                    auto coreColor=scaled(RGBWPixel(80,110,180,255),core);
                    for(unsigned channel=0;channel<4;++channel)
                        burstColor.col[channel]=std::max(burstColor.col[channel],coreColor.col[channel]);
                    for(unsigned channel=0;channel<4;++channel)
                        color.col[channel]=std::max(color.col[channel],burstColor.col[channel]);
                }
              }
                break;
            }
            case PatternID::ColorTide: { // Color Tide: fill upward, then recede into the next hue.
                v=std::clamp((tideLevel-coordinate.tideHeight)/tideBlendWidth+0.5f,0.0f,1.0f);
                // Each half-cycle replaces the previous color. Swap the fill
                // roles on the falling tide so both turning points stay continuous.
                const float blend=tideRising ? v : 1-v;
                for(unsigned k=0;k<4;++k) color.col[k]=uint8_t(tideFirst.col[k]*blend+tideSecond.col[k]*(1-blend));
                break;
            }
            case PatternID::PanoramaWave: v=softSpot(x-movingCenter,0.4f); hue=190+40*x; break;
            case PatternID::CenterRipple: v=fifthPower(0.5f+0.5f*std::cos(coordinate.radialPhase-t*3)); hue=190+40*r; break;
            case PatternID::NorthernLights: // Northern Lights: continuous curtains across the span.
                v=0.15f+0.85f*square(0.5f+0.5f*std::sin(x*7+(coordinate.curtainHeightSin*curtainTimeCos+coordinate.curtainHeightCos*curtainTimeSin)-t/2));
                hue=145+110*(0.5f+0.5f*(coordinate.curtainHueSin[wing%2]*curtainHueCos+coordinate.curtainHueCos[wing%2]*curtainHueSin)); break;
            case PatternID::Horizon: // Horizon: sunset with a shared moving horizontal glow.
                hue=5+45*y; v=0.2f+0.5f*y;
                color=RGBWPixel::fromHSV(hue,1,v);
                color.w=uint8_t(160*softSpot(y-movingCenter,0.14f)); break;
            case PatternID::BayBridge: {
                const float noise=perlin((wing?1:-1)*coordinate.noiseX*3.0f+17.3f,coordinate.tideHeight*3.0f+9.1f,t*0.48f+2.7f);
                const float level=std::clamp(0.5f+noise*0.8f,0.0f,1.0f);
                color=scaled(selectedColor,level);
                break;
            }
            case PatternID::Pendulum:
                color=scaled(pendulumColor,softSpot(x-movingCenter,0.35f)); break;
            case PatternID::SplitAndRejoin: { // Mirrored tip -> root -> tip loop.
                const float center=phase<2?1-phase/2:(phase-2)/2;
                v=softSpot(r-center,0.16f);
                hue=std::floor(t/4)*70+phase*15; break;
            }
            default: break; // Other IDs have dedicated Pattern implementations.
            }
            // Explicit RGBW colors above; other effects use saturated RGB.
            if(id!=PatternID::Comet && id!=PatternID::Prism && id!=PatternID::Lightning && id!=PatternID::TwinkleConstellation && id!=PatternID::ColorTide && id!=PatternID::Horizon && id!=PatternID::Pendulum && id!=PatternID::BayBridge)
                color=RGBWPixel::fromHSV(unit(hue/360)*360,1,std::clamp(v,0.0f,1.0f));
            c.setPixel(color,i);
        }
    }
};
// Fixed storage and bounded substeps keep rendering responsive to BLE.
struct Particles : Pattern {
    // Two strip lengths: left root -> tip -> root, then right in reverse.
    static float loop(float position) { return position-2*std::floor(position/2); }
    struct Particle {
        float position=0, velocity=0, acceleration=0;
        bool active=false;
    };
    struct Explosion { float position=0, age=2.4f; };
    struct Simulation {
        Particle particles[10]{};
        Explosion explosions[5]{};
        float lastTime=0, spawnTime=0;
        uint32_t random=1;
        bool initialized=false;
        bool nextDirectionPositive=true;
        float next() {
            random=hash(random);
            return float(random%10000)/10000;
        }
        void spawn() {
            for(auto& particle:particles) if(!particle.active) {
                particle.position=2*next();
                particle.velocity=(0.08f+next()*0.20f)*(nextDirectionPositive?1:-1);
                particle.acceleration=std::copysign(0.003f+next()*0.117f,particle.velocity);
                particle.active=true;
                nextDirectionPositive=!nextDirectionPositive;
                break;
            }
        }
        void step(float dt) {
            for(auto& e:explosions) e.age+=dt;
            spawnTime+=dt;
            if(spawnTime>=1) { spawnTime-=1; spawn(); }
            float before[10]{}, travel[10]{};
            for(unsigned i=0;i<10;++i) {
                auto& p=particles[i];
                before[i]=p.position;
                if(!p.active) continue;
                p.velocity+=p.acceleration*dt;
                travel[i]=p.velocity*dt;
                p.position=loop(p.position+travel[i]);
            }
            for(unsigned i=0;i<10;++i) for(unsigned j=i+1;j<10;++j) {
                auto& firstParticle=particles[i];
                auto& secondParticle=particles[j];
                if(!firstParticle.active || !secondParticle.active ||
                   firstParticle.velocity*secondParticle.velocity>=0 ||
                   std::abs(firstParticle.velocity-secondParticle.velocity)<1.80f) continue;
                // Swept meeting test includes wraparound and prevents tunneling.
                float relativeTravel=travel[i]-travel[j];
                if(relativeTravel==0) continue;
                // Select the next meeting in the direction of relative travel,
                // even when uncapped motion spans more than half/full loops.
                float separation=relativeTravel>0 ? loop(before[j]-before[i])
                                                  : -loop(before[i]-before[j]);
                float fraction=separation/relativeTravel;
                if(fraction<0 || fraction>1) continue;
                auto* flash=&explosions[0];
                for(auto& e:explosions) if(e.age>flash->age) flash=&e;
                *flash={loop(before[i]+travel[i]*fraction),0};
                firstParticle.active=secondParticle.active=false;
            }
        }
    };
    mutable Simulation simulation;
    Particles() : Pattern(PatternID::Particles,"Particles",false,true) {}
    void render(RGBWCanvas& c,float t,unsigned wing) const override {
        auto& sim=simulation;
        if(!sim.initialized || t<sim.lastTime) {
            sim=Simulation{};
            sim.random=hash(907);
            sim.spawn(); // Show a particle immediately, even at the lowest speed.
            sim.initialized=true;
            sim.lastTime=t;
        }
        // Cap catch-up after suspension; normal frames integrate at <= 20 ms.
        float remaining=std::min(0.25f,t-sim.lastTime);
        while(remaining>0) {
            float dt=std::min(0.02f,remaining);
            sim.step(dt); remaining-=dt;
        }
        sim.lastTime=t;
        const float dotRadius=std::max(0.024f,4.5f/c.count);
        float explosionRadii[5],explosionFades[5];
        for(unsigned explosion=0;explosion<5;++explosion) {
            explosionRadii[explosion]=1.04f+0.10f*sim.explosions[explosion].age;
            explosionFades[explosion]=1-sim.explosions[explosion].age/2.4f;
        }
        for(size_t i=0;i<c.count;++i) {
            float local=(float(i)+0.5f)/c.count;
            float u=wing%2 ? 2-local : local;
            float dot=0,red=0;
            for(const auto& p:sim.particles) if(p.active) {
                float d=std::abs(u-p.position); d=std::min(d,2-d);
                dot=std::max(dot,softSpot(d,dotRadius));
            }
            for(unsigned explosion=0;explosion<5;++explosion) {
                const auto& e=sim.explosions[explosion];
                if(e.age>=2.4f) continue;
                float d=std::abs(u-e.position); d=std::min(d,2-d);
                float edge=softSpot(d,explosionRadii[explosion]);
                float fade=explosionFades[explosion];
                red=std::min(1.0f,red+edge*edge*fade*fade);
            }
            RGBWPixel color(0,uint8_t(255*dot),uint8_t(255*dot));
            if(red>0) {
                color=color.corrected(c.gamma);
                RGBWPixel explosionColor(255, 0, 0, 0, true);
                color.r=uint8_t(explosionColor.r*red);
            }
            c.setPixel(color,i);
        }
    }
};
#include "MotionPatterns.h"

AddedPattern added[]={
    {PatternID::FeatherChase,"Feather Chase",true,stripSegmentCount*chaseStepSeconds},
    {PatternID::Aurora,"Aurora",false},{PatternID::Comet,"Comet",true,3},
    {PatternID::Heartbeat,"Heartbeat",true,1,0},{PatternID::Embers,"Embers",false,1/0.18f},
    {PatternID::Rain,"Rain",false,1/0.65f,240},{PatternID::Prism,"Prism",true,12},
    {PatternID::Lightning,"Lightning",false},
    {PatternID::TwinkleConstellation,"Twinkle Constellation",false,0,patternColorChannels|8},
    {PatternID::ColorTide,"Color Tide",true,2.5f},{PatternID::PanoramaWave,"Panorama Wave",false,5},
    {PatternID::CenterRipple,"Center Ripple",true,6.2831853f/3},{PatternID::NorthernLights,"Northern Lights",false},
    {PatternID::Horizon,"Horizon",true,6.2831853f*4},{PatternID::Pendulum,"Pendulum",false,16},
    {PatternID::SplitAndRejoin,"Split and Rejoin",true,4},
    {PatternID::BayBridge,"Bay Bridge",false,0,patternColorChannels|8}
};
Solid off(PatternID::Off,"Off",colorBlack);
Color color;
Breathing breathe;
Rainbow rainbow; Wave wave; Fire fire; Sparkles sparkles; Flash flash; ZigZag zigzag; Flap flap; Campfire campfire; FeatherTest featherTest; Align align; Particles particles; Wobble wobble; Boing boing;
FlowField flowField;
FastLEDEffects::Pacifica pacifica; FastLEDEffects::TwinkleFox twinkleFox; FastLEDEffects::Particles fastLEDParticles;
MotionEffect wingtipTrails(PatternID::WingtipTrails,"Wingtip Trails"),
    footfallRipples(PatternID::FootfallRipples,"Footfall Ripples",true),
    liquidLight(PatternID::LiquidLight,"Liquid Light"),
    featherFan(PatternID::FeatherFan,"Feather Fan"), wake(PatternID::Wake,"Wake"),
    pendulumKick(PatternID::PendulumKick,"Pendulum Kick"), motion(PatternID::Motion,"Motion");
const Pattern* patterns[]={&off,&rainbow,nullptr,nullptr,&breathe,&wave,&fire,&sparkles,&flash,&zigzag,&flap,&campfire,&featherTest,&added[0],&added[1],&added[2],&added[3],&added[4],&added[5],&added[6],&added[7],&added[8],&added[9],&added[10],&added[11],&added[12],&added[13],&added[14],nullptr,&added[15],&align,&particles,&wobble,&boing,&added[16],&pacifica,&twinkleFox,&fastLEDParticles,&flowField,nullptr,&wingtipTrails,&footfallRipples,&liquidLight,&featherFan,&wake,&pendulumKick,&motion,&color};
static_assert(std::size(patterns)==patternIDLimit);
}
const Pattern& pattern(uint16_t id) { return *patterns[isSelectablePattern(id) ? id : 0]; }
uint16_t stepAlphabeticalPattern(uint16_t id,int steps) {
    static const auto sorted=[] {
        std::array<const Pattern*,patternCount> order{};
        std::copy_if(std::begin(patterns),std::end(patterns),order.begin(),[](auto* entry) { return entry!=nullptr; });
        std::sort(order.begin(),order.end(),[](const Pattern* first,const Pattern* second) {
            return std::strcmp(first->name,second->name)<0;
        });
        return order;
    }();
    int position=0;
    for(unsigned index=0;index<patternCount;++index) {
        if(static_cast<uint16_t>(sorted[index]->id)==id) {
            position=int(index);
            break;
        }
    }
    const int count=int(patternCount);
    const int next=(position+steps%count+count)%count;
    return static_cast<uint16_t>(sorted[next]->id);
}
namespace {
template<bool MotionCatalog> const auto& encodedCatalog() {
    static const auto bytes=[] {
        std::vector<const Pattern*> sorted;
        for(size_t id=0;id<patternIDLimit;++id)
            if(patterns[id] && isMotionPattern(id)==MotionCatalog) sorted.push_back(patterns[id]);
        std::sort(sorted.begin(),sorted.end(),[](const Pattern* first,const Pattern* second) {
            auto group=[](PatternID id) {
                return id==PatternID::Align?1:id==PatternID::FeatherTest?2:id==PatternID::Off?3:0;
            };
            if(group(first->id)!=group(second->id)) return group(first->id)<group(second->id);
            return std::strcmp(first->name,second->name)<0;
        });
        std::vector<char> result{5,char(sorted.size())};
        for(const auto* pattern:sorted) {
            result.push_back(char(pattern->id));
            result.push_back(char(unsigned(pattern->mirrors)|(unsigned(pattern->hasSpeed)<<1) |
                                  (unsigned(pattern->defaultColor!=noPatternColor)<<2)));
            result.insert(result.end(),pattern->name,pattern->name+std::strlen(pattern->name)+1);
        }
        return result;
    }();
    return bytes;
}
}
const char* catalog(bool motion) {
    return motion ? encodedCatalog<true>().data()
                  : encodedCatalog<false>().data();
}
size_t catalogSize(bool motion) {
    return motion ? encodedCatalog<true>().size()
                  : encodedCatalog<false>().size();
}
}
