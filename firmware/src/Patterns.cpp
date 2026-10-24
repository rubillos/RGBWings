#include "Patterns.h"
#include <cmath>
#include <cstdio>
#include <algorithm>
#include <vector>

namespace Wings {
namespace {
struct Solid : Pattern {
    RGBWPixel color;
    Solid(uint16_t id, const char* name, RGBWPixel c) : Pattern(id,name,true,false), color(c) {}
    void render(RGBWCanvas& c, float, unsigned) const override { c.setPixelRange(color); }
};
struct Breathing : Pattern {
    RGBWPixel color;
    Breathing(uint16_t id, const char* name, RGBWPixel c) : Pattern(id,name,true,true), color(c) {}
    void render(RGBWCanvas& c, float t, unsigned) const override {
        const float level=0.25f+0.75f*(0.5f-0.5f*std::cos(t*6.2831853f/5));
        c.setPixelRange(RGBWPixel(uint8_t(color.r*level),uint8_t(color.g*level),
                                 uint8_t(color.b*level),uint8_t(color.w*level)));
    }
};
// Provisional geometry: upper root -> tip -> lower root. The upper/lower
// lengths are assumed equal until the tip and feather indices are measured.
float height(size_t i,size_t count) {
    const float u=(float(i)+0.5f)/count;
    return u<0.5f ? 0.6f+0.4f*std::sin(u*6.2831853f)
                  : 0.6f*(1-(u-0.5f)*2);
}
float softSpot(float distance,float radius) {
    return std::max(0.0f,1.0f-std::abs(distance)/radius);
}
struct Rainbow : Pattern {
    Rainbow() : Pattern(1,"Rainbow",true,true) {}
    void render(RGBWCanvas& c, float t, unsigned) const override {
        constexpr RGBWPixel palette[]={colorRed,colorOrange,colorYellow,colorGreen,colorCyan,colorBlue,colorPurple};
        constexpr size_t colors=sizeof(palette)/sizeof(palette[0]);
        for(size_t i=0;i<c.count;++i) {
            float position=std::fmod(float(i)/c.count+t/12,1.0f)*colors;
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
struct Wave : Pattern {
    Wave() : Pattern(5,"Wave",true,true) {}
    void render(RGBWCanvas& c, float t, unsigned) const override {
        c.clear();
        const float level=1.1f-std::fmod(t/4,1.0f)*1.3f;
        for(size_t i=0;i<c.count;++i) {
            float intensity=softSpot(height(i,c.count)-level,0.18f);
            c.setPixel(RGBWPixel(0,uint8_t(90*intensity),uint8_t(255*intensity),uint8_t(50*intensity)),i);
        }
    }
};
uint32_t hash(uint32_t x) { x ^= x>>16; x *= 0x7feb352d; x ^= x>>15; x *= 0x846ca68b; return x^(x>>16); }
struct Fire : Pattern {
    Fire() : Pattern(6,"Fire",false,true) {}
    void render(RGBWCanvas& c,float t,unsigned wing) const override {
        for(size_t i=0;i<c.count;++i) {
            // Each strip end is a flame origin. Increasing elevation follows
            // either edge inward toward the tip, independently on each wing.
            float elevation=c.count>1 ? 2.0f*std::min(i,c.count-1-i)/(c.count-1) : 0;
            float edgePhase=i<c.count/2 ? 0.0f : 1.7f;
            float flicker=0.5f+0.5f*std::sin(elevation*12-t*7+wing*2.1f+edgePhase);
            float surge=0.5f+0.5f*std::sin(t*2.3f+wing*3.4f+edgePhase);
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
// Each half-strip has its own heat cells and random stream; no FastLED delays.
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
                size_t count=side==0 ? (heat.size()+1)/2 : heat.size()/2;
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
    Campfire() : Pattern(11,"Campfire",false,true) {}
    void render(RGBWCanvas& c,float t,unsigned wing) const override {
        auto& sim=simulations[wing%2];
        if(!sim.initialized || sim.heat.size()!=c.count || t<sim.lastTime || t==0)
            sim.reset(c.count,wing);
        uint32_t tick=uint32_t(t*60);
        // Limit catch-up after Adjust or a stalled frame to keep BLE responsive.
        unsigned steps=std::min(uint32_t(8),tick-sim.tick);
        for(unsigned step=0;step<steps;++step) sim.step();
        sim.tick=tick; sim.lastTime=t;
        size_t half=(c.count+1)/2;
        for(size_t i=0;i<c.count;++i) {
            unsigned temperature=(unsigned(sim.heat[i])*191)/255;
            uint8_t ramp=(temperature&63)<<2;
            RGBWPixel color;
            if(temperature>128) color=RGBWPixel(255-ramp,255-ramp,0,ramp);
            else if(temperature>64) color=RGBWPixel(255,ramp,0);
            else color=RGBWPixel(ramp,0,0);
            // Roots at index 0 and the final index; diffusion meets at the tip.
            size_t pixel=i<half ? i : c.count-1-(i-half);
            c.setPixel(color,pixel);
        }
    }
};
struct Sparkles : Pattern {
    Sparkles() : Pattern(7,"Sparkles",false,true) {}
    void render(RGBWCanvas& c,float t,unsigned wing) const override {
        c.clear();
        // Overlapping seeded events: fast soft onset, slower fade, spatial taper.
        const int tick=int(t*4);
        for(int age=0;age<4;++age) {
            int event=tick-age;
            if(event<0) continue;
            float life=t-float(event)/4;
            if(life>=0.8f) continue;
            float envelope=life<0.08f ? life/0.08f : (0.8f-life)/0.72f;
            uint32_t seed=hash(uint32_t(event)+wing*104729+17);
            float center=float(seed%10000)/10000*c.count;
            float radius=4.0f*std::max(2.0f,c.count/40.0f);
            for(size_t i=0;i<c.count;++i) {
                float distance=std::abs(float(i)+0.5f-center);
                distance=std::min(distance,float(c.count)-distance);
                uint8_t value=uint8_t(255*envelope*softSpot(distance,radius));
                c.pixels[i].w=std::max(c.pixels[i].w,value);
            }
        }
    }
};
struct Flash : Pattern {
    Flash() : Pattern(8,"Flash",true,true) {}
    void render(RGBWCanvas& c,float t,unsigned) const override {
        c.clear();
        // A bounded, seeded schedule keeps mirrored rendering independent of
        // call order and handles skipped frames without catch-up work.
        struct Schedule {
            float starts[64]{},period=0;
            Schedule() {
                for(unsigned i=0;i<64;++i) {
                    period+=0.3f+float(hash(i+93)%701)/1000;
                    starts[i]=period;
                }
            }
        };
        static const Schedule schedule;
        for(float start:schedule.starts) {
            if(t<start) continue;
            float elapsed=std::fmod(t-start,schedule.period);
            if(elapsed>0.65f) continue;
            float progress=elapsed/0.65f;
            // Paired pulses travel from tip to roots. Closely spaced pulses
            // overlap without truncating the preceding full-intensity flash.
            float centers[]={c.count*0.5f*(1-progress),c.count*0.5f*(1+progress)};
            for(size_t i=0;i<c.count;++i) {
                float radius=std::max(2.0f,c.count/35.0f);
                float distance=std::min(std::abs(float(i)+0.5f-centers[0]),
                                        std::abs(float(i)+0.5f-centers[1]));
                float glow=std::clamp(radius-distance,0.0f,1.0f);
                uint8_t value=std::max(c.pixels[i].w,uint8_t(255*glow));
                c.setPixel(RGBWPixel(value,value,value,value),i);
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
            reverseAt=0.1f+float(hash(seed+1)%201)/1000;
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
    ZigZag() : Pattern(9,"Zig Zag",false,true) {}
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
        c.setDot(f.color,position*c.count,std::max(1.0f,c.count/72.0f));
    }
};
struct Flap : Pattern {
    Flap() : Pattern(10,"Flap",true,true) {}
    void render(RGBWCanvas& c,float t,unsigned) const override {
        // Start/end meet at the side of the circle, not at its top.
        float band=1.15f-2.3f*std::fmod(t/3,1.0f);
        for(size_t i=0;i<c.count;++i) {
            float y=std::sin((float(i)+0.5f)/c.count*6.2831853f);
            float glow=softSpot(y-band,0.25f);
            c.setPixel(RGBWPixel(0,uint8_t(140*glow),uint8_t(255*glow),uint8_t(70*glow)),i);
        }
    }
};
Solid off(0,"Off",colorBlack);
Breathing white(2,"White",colorWhiteW),red(3,"Red",colorRed),green(4,"Green",colorGreen);
Rainbow rainbow; Wave wave; Fire fire; Sparkles sparkles; Flash flash; ZigZag zigzag; Flap flap; Campfire campfire;
const Pattern* patterns[]={&off,&rainbow,&white,&red,&green,&wave,&fire,&sparkles,&flash,&zigzag,&flap,&campfire};
}
const Pattern& pattern(uint16_t id) { return *patterns[id < patternCount ? id : 0]; }
const char* catalog() {
    // Generated once from the same objects that render the LEDs.
    static char json[512]{};
    if (!json[0]) {
        size_t used = snprintf(json,sizeof(json),"{\"version\":5,\"patterns\":[");
        for(unsigned n=0;n<patternCount;++n) {
            const auto& p=pattern((n+1)%patternCount);
            used += snprintf(json+used,sizeof(json)-used,
                "%s{\"id\":%u,\"name\":\"%s\",\"flags\":%u}",
                n ? ",":"",p.id,p.name,unsigned(p.mirrors)|(unsigned(p.hasSpeed)<<1));
        }
        snprintf(json+used,sizeof(json)-used,"]}");
    }
    return json;
}
}
