#include "../../firmware/src/WingsState.h"
#include <cassert>
#include <iostream>
#include <cstring>
#include <cmath>
#include <vector>
using namespace Wings;
uint8_t apply(State& s,std::initializer_list<uint8_t> d) {return s.apply(d.begin(),d.size());}
int main() {
    State s;
    for(uint16_t retired : {10,14,19,24,26,29,31}) {
        assert(!isSelectablePattern(retired));
        assert(pattern(retired).id==PatternID::Off);
        assert(restoredPatternID(retired)==static_cast<uint16_t>(PatternID::Wobble));
    }
    assert(restoredPatternID(2)==static_cast<uint16_t>(PatternID::Breathe));
    assert(restoredPatternID(3)==static_cast<uint16_t>(PatternID::Breathe));
    assert(restoredPatternID(39)==static_cast<uint16_t>(PatternID::Breathe));
    assert(restoredPatternID(28)==static_cast<uint16_t>(PatternID::Heartbeat));
    assert(restoredPatternID(65535)==static_cast<uint16_t>(PatternID::Wobble));
    assert(s.patternID==static_cast<uint16_t>(PatternID::Wobble) && s.bytes()[0]==5);
    assert(apply(s,{5,7,2,0,128})==0 && s.brightness==128);
    for(uint8_t id=0;id<patternIDLimit;++id) {
        if(!isSelectablePattern(id)) continue;
        auto restart=s.restart;
        assert(apply(s,{5,0,1,0,id,0})==0 && s.patternID==id && s.restart==restart+1);
        assert(s.bytes()[1]==(pattern(id).mirrors?0:1) && s.brightness==128);
        assert(apply(s,{5,0,3,0,100,0})==(pattern(id).hasSpeed?0:5));
    }
    auto reject=[&](std::initializer_list<uint8_t> d,uint8_t error) {
        auto before=s.bytes(); auto restart=s.restart;
        assert(apply(s,d)==error && s.bytes()==before && s.restart==restart);
    };
    reject({5,0,4,0,0},2); reject({1,0,2,0,0},1);
    reject({5,0,2,1,0},4); reject({5,0,2,0},3);
    reject({5,0,7},3); reject({5,0,7,0,0},3);
    reject({4,0,7,0},1); reject({5,0,7,1},4);
    const auto beforeBatteryReset=s.bytes();
    const auto restartBeforeBatteryReset=s.restart;
    assert(apply(s,{5,0,7,0})==0 && s.bytes()==beforeBatteryReset && s.restart==restartBeforeBatteryReset);
    reject({5,0,1,0,uint8_t(patternIDLimit),0},6); reject({5,0,3,0,201,0},5);
    reject({5,0,3,0,9,0},5);
    for(uint8_t id : {2,3,10,14,19,24,26,28,29,31,39}) reject({5,0,1,0,id,0},6);
    assert(apply(s,{5,0,1,0,4,0})==0 && s.color()==120);
    reject({5,0,6,0,7,0,0,0},5); // Stale pattern ID.
    reject({5,0,6,0,4,0,104,1},5); // Hue 360.
    reject({5,0,6,0,4,0,16,16},5); // Channel mask outside four bits.
    reject({5,0,6,0,4,0,9},3);
    const auto restart=s.restart;
    assert(apply(s,{5,0,6,0,4,0,9,16})==0 && s.color()==0x1009 && s.restart==restart);
    assert(s.bytes()[27]==9 && s.bytes()[28]==16);
    assert(apply(s,{5,0,1,0,7,0})==0 && s.color()==0x1008);
    assert(apply(s,{5,0,6,0,7,0,0,16})==0 && s.color()==0x1000);
    assert(apply(s,{5,0,1,0,1,0})==0 && s.color()==noPatternColor);
    reject({5,0,6,0,1,0,0,0},5);
    assert(apply(s,{5,0,1,0,7,0})==0 && s.color()==0x1000);
    assert(apply(s,{5,0,6,0,7,0,8,16})==0 && s.color()==0x1008);
    assert(apply(s,{5,0,1,0,4,0})==0 && s.color()==0x1009);
    assert(apply(s,{5,0,5,0,1,0,0,0})==0);
    reject({5,0,6,0,4,0,0,0},5);
    for(int id=0;id<256;++id) for(size_t n=0;n<=20;++n) {
        uint8_t d[20]={5,0,uint8_t(id)}; State t; auto before=t.bytes();
        if(t.apply(d,n)!=0) assert(t.bytes()==before);
    }
    RGBWPixel a[147],b[147]; RGBWCanvas left(a,147),right(b,147); Engine engine;
    uint32_t now=0;
    engine.renderPattern(s,left,right,now);
    assert(apply(s,{5,0,5,0,0,0,0,0})==0);
    engine.renderPattern(s,left,right,now+=2500000);
    assert(a[0].r==255 && a[0].w==255 && a[0].g==0 && a[0].b==0);
    assert(apply(s,{5,0,6,0,4,0,120,0})==0);
    for(uint8_t id=0;id<firstMotionPatternID;++id) {
        if(!isSelectablePattern(id)) continue;
        apply(s,{5,0,1,0,id,0}); s.brightness=255;
        engine.renderPattern(s,left,right,now+=16667);
        auto initial=std::array<RGBWPixel,147>{}; std::copy(a,a+147,initial.begin());
        engine.renderPattern(s,left,right,now+=500000);
        bool different=false, animated=false;
        for(int i=0;i<147;++i) {
            for(int channel=0;channel<4;++channel) {
                different |= a[i].col[channel]!=b[i].col[channel];
                animated |= a[i].col[channel]!=initial[i].col[channel];
            }
            if(id==0) assert(a[i].r==0 && a[i].g==0 && a[i].b==0 && a[i].w==0);
            if(id==4) assert(a[i].g>0 && a[i].r==0 && a[i].b==0 && a[i].w==0);
        }
        // Slow effects can have quiet intervals: observe a full cycle rather
        // than requiring every effect to change at the half-second sample.
        if(id>=13) {
            for(unsigned frame=1;frame<=240;++frame) {
                pattern(id).render(left,float(frame)/20,0);
                pattern(id).render(right,float(frame)/20,1);
                for(size_t i=0;i<147;++i) for(unsigned channel=0;channel<4;++channel) {
                    animated |= a[i].col[channel]!=initial[i].col[channel];
                    different |= a[i].col[channel]!=b[i].col[channel];
                    if(pattern(id).mirrors) assert(a[i].col[channel]==b[i].col[channel]);
                }
            }
        }
        if(pattern(id).mirrors) assert(!different);
        else assert(different);
        if(id!=8) assert(animated==pattern(id).hasSpeed);
        else {
            bool sawFlash=false, sawDark=false;
            for(int frame=0;frame<360;++frame) {
                pattern(Wings::PatternID::Flash).render(left,float(frame)/60,0);
                bool lit=false; for(auto& pixel:a) lit |= pixel.w>0;
                if(lit) {
                    uint8_t peak=0;
                    for(auto& pixel:a) {
                        peak=std::max(peak,pixel.w);
                        assert(pixel.r==0 && pixel.g==0 && pixel.b==0);
                        assert(!pixel.direct); // Global brightness is not bypassed.
                    }
                    assert(peak==255); // No fade as the flash travels.
                }
                sawFlash |= lit; sawDark |= !lit;
            }
            assert(sawFlash && sawDark);
        }
    }
    // Each heartbeat is two traveling red pulses on both edges, then a pause.
    {
        std::vector<RGBWPixel> pixels(1470);
        RGBWCanvas canvas(pixels.data(),pixels.size());
        for(size_t upper:{size_t(169),size_t(509),size_t(679)}) {
            float radius=(float(upper)+0.5f)/680;
            float arrival=(radius+0.14f)/3;
            // Corresponding location on the return edge.
            size_t lower=size_t(1470-radius*790);
            pattern(Wings::PatternID::Heartbeat).render(canvas,arrival,0);
            assert(pixels[upper].r>=254 && pixels[lower].r>=250);
            if(upper==169) assert(pixels[679].r==0); // Has not reached the tip.
            pattern(Wings::PatternID::Heartbeat).render(canvas,arrival+0.12f,0);
            assert(pixels[upper].r==0 && pixels[lower].r==0); // Between pulses.
            pattern(Wings::PatternID::Heartbeat).render(canvas,arrival+0.24f,0);
            assert(pixels[upper].r>=203 && pixels[lower].r>=200);
            pattern(Wings::PatternID::Heartbeat).render(canvas,arrival+1,0);
            assert(pixels[upper].r>=254); // Next heartbeat repeats the path.
        }
        for(unsigned frame=0;frame<100;++frame) {
            pattern(Wings::PatternID::Heartbeat).render(canvas,float(frame)/100,0);
            for(const auto& pixel:pixels) {
                assert(pixel.g==0 && pixel.b==0 && pixel.w==0 && !pixel.direct);
                if(frame>=68) assert(pixel.r==0); // Pause after both reach the tip.
            }
        }
        // Soft edge: intensity tapers away from the pulse center.
        pattern(Wings::PatternID::Heartbeat).render(canvas,(0.5f+0.14f)/3,0);
        assert(pixels[339].r>pixels[369].r && pixels[369].r>pixels[410].r);
    }
    // Align and the feather effects use the installed boundaries exactly.
    constexpr size_t boundaries[]={0,68,82,96,109,121,132,137,140,143,145,147};
    pattern(PatternID::Align).render(left,0,0);
    pattern(PatternID::Align).render(right,17,1);
    for(size_t segment=0;segment<11;++segment) {
        const auto color=a[boundaries[segment]];
        assert(std::max({color.r,color.g,color.b,color.w})==255 && !color.direct);
        assert(color.w==(segment==0?255:0));
        for(size_t previous=0;previous<segment;++previous)
            assert(std::memcmp(a[boundaries[previous]].col,color.col,4)!=0);
        for(size_t index=boundaries[segment];index<boundaries[segment+1];++index) {
            // On the installed 147-LED layout, the first notch projects to
            // upper-edge LED 50. LEDs 50–67 use 30% W-channel white.
            const auto expected=segment==0 && index>=50 ? RGBWPixel(0,0,0,77) : color;
            assert(std::memcmp(a[index].col,expected.col,4)==0);
            assert(std::memcmp(b[index].col,expected.col,4)==0);
            assert(!a[index].direct && !b[index].direct);
        }
    }
    for(size_t step=0;step<=10;++step) {
        const size_t segment=1+step%10;
        pattern(PatternID::FeatherTest).render(left,step*0.5f,0);
        for(size_t index=0;index<num_leds_per_strip;++index) {
            assert(a[index].w==((index>=boundaries[segment] && index<boundaries[segment+1])?255:0));
            assert(!a[index].r && !a[index].g && !a[index].b && !a[index].direct);
        }
    }
    for(size_t step=0;step<=11;++step) {
        const size_t segment=step%11;
        pattern(PatternID::FeatherChase).render(left,step*0.3f+0.001f,0);
        pattern(PatternID::FeatherChase).render(right,step*0.3f+0.001f,1);
        for(size_t index=boundaries[segment];index<boundaries[segment+1];++index)
            assert(std::max({a[index].r,a[index].g,a[index].b})>=254);
        const size_t previous=(segment+10)%11;
        for(size_t index=boundaries[previous];index<boundaries[previous+1];++index) {
            const auto peak=std::max({a[index].r,a[index].g,a[index].b});
            assert(peak>=202 && peak<=205); // Previous edge is still about 80% bright.
        }
        for(size_t index=0;index<147;++index)
            assert(std::memcmp(a[index].col,b[index].col,4)==0);
    }
    // Detect pulse launches at the tip over multiple schedule repetitions.
    bool tipWasLit=false;
    float lastLaunch=0, shortest=2, longest=0;
    unsigned launches=0;
    for(int sample=0;sample<100000;++sample) {
        float t=sample/1000.0f;
        pattern(Wings::PatternID::Flash).render(left,t,0);
        bool tipLit=a[67].w>0 || a[68].w>0;
        if(tipLit && !tipWasLit) {
            float interval=t-lastLaunch;
            if(launches>0) {
                assert(interval>=0.298f && interval<=1.002f);
                shortest=std::min(shortest,interval); longest=std::max(longest,interval);
            }
            lastLaunch=t; ++launches;
        }
        tipWasLit=tipLit;
    }
    assert(launches>100 && longest-shortest>0.3f);
    // First Flash launch waits half a real second at every supported speed.
    for(unsigned speed: {10u,100u,200u}) {
        State flashState;
        flashState.patternID=static_cast<uint16_t>(PatternID::Flash);
        flashState.speed=speed;
        Engine flashEngine;
        flashEngine.renderPattern(flashState,left,right,1000000);
        flashEngine.renderPattern(flashState,left,right,1499000);
        for(const auto& pixel:a) assert(pixel.w==0);
        flashEngine.renderPattern(flashState,left,right,1500000);
        assert(a[67].w>0 && b[67].w>0);
        flashEngine.renderPattern(flashState,left,right,1600000);
        assert(std::abs(flashEngine.phase-0.1*speed/100)<0.00001);
    }
    // Campfire's four roots evolve independently and reset deterministically.
    pattern(Wings::PatternID::Campfire).render(left,0,0); pattern(Wings::PatternID::Campfire).render(right,0,1);
    unsigned totals[4]{};
    bool differentEdges=false;
    for(int frame=1;frame<=600;++frame) {
        pattern(Wings::PatternID::Campfire).render(left,frame/60.0f,0);
        pattern(Wings::PatternID::Campfire).render(right,frame/60.0f,1);
        for(int i=0;i<68;++i) {
            totals[0]+=a[i].r+a[i].w; totals[1]+=a[146-i].r+a[146-i].w;
            totals[2]+=b[i].r+b[i].w; totals[3]+=b[146-i].r+b[146-i].w;
            differentEdges |= a[i].r!=a[146-i].r || a[i].w!=a[146-i].w;
        }
    }
    for(auto total:totals) assert(total>0);
    assert(differentEdges && totals[0]!=totals[2] && totals[1]!=totals[3]);
    pattern(Wings::PatternID::Campfire).render(left,0,0);
    for(auto& pixel:a) assert(pixel.r==0 && pixel.g==0 && pixel.b==0 && pixel.w==0);
    // Small/odd strip sizes and a long pause stay bounded and in range.
    for(size_t count:{size_t(1),size_t(3),size_t(145)}) {
        std::vector<RGBWPixel> pixels(count); RGBWCanvas canvas(pixels.data(),count);
        pattern(Wings::PatternID::Campfire).render(canvas,0,0);
        pattern(Wings::PatternID::Campfire).render(canvas,1000,0);
    }
    // Red roots gain orange/yellow/white as flames rise inward on both edges.
    for(unsigned wing=0;wing<2;++wing) {
        for(int sample=0;sample<60;++sample) {
            pattern(Wings::PatternID::Fire).render(left,sample/20.0f,wing);
            assert(a[0].r==255 && a[146].r==255);
            assert(a[0].g==0 && a[0].w==0 && a[146].g==0 && a[146].w==0);
            assert(a[67].g>a[0].g && a[68].g>a[146].g);
        }
    }
    bool orange=false,yellow=false,white=false;
    unsigned whiteFrames=0;
    for(int frame=0;frame<1200;++frame) {
        pattern(Wings::PatternID::Fire).render(left,frame/60.0f,0);
        bool hasWhite=false;
        for(auto& pixel:a) {
            orange |= pixel.r==255 && pixel.g>40 && pixel.g<180;
            yellow |= pixel.r==255 && pixel.g>=180 && pixel.w==0;
            hasWhite |= pixel.w>20;
        }
        white |= hasWhite; whiteFrames+=hasWhite;
    }
    assert(orange && yellow && white && whiteFrames<1200);
    // A single sparkle at peak intensity spans about 29 pixels (was ~7).
    for(unsigned wing=0;wing<2;++wing) {
        pattern(Wings::PatternID::Sparkles).render(left,0.08f,wing);
        unsigned lit=0;
        for(auto& pixel:a) lit+=pixel.w>0;
        assert(lit>=28 && lit<=30);
    }
    auto centroid=[&]() {
        float total=0,weighted=0;
        for(int i=0;i<147;++i) {
            float weight=a[i].r+a[i].g+a[i].b+a[i].w;
            total+=weight; weighted+=weight*(i+0.5f);
        }
        assert(total>0); return weighted/total;
    };
    for(unsigned wing=0;wing<2;++wing) {
        pattern(Wings::PatternID::ZigZag).render(left,0,wing);
        float previous=centroid();
        assert(previous>=36 && previous<=108);
        float direction=0, reversal=0;
        bool restarted=false;
        for(int sample=1;sample<1500;++sample) {
            float t=sample/500.0f;
            pattern(Wings::PatternID::ZigZag).render(left,t,wing);
            float position=centroid(), delta=position-previous;
            if(std::abs(delta)>10) {restarted=true; break;}
            if(std::abs(delta)>0.02f) {
                if(direction==0) direction=delta;
                else if(delta*direction<0 && reversal==0) reversal=t;
            }
            previous=position;
        }
        assert(reversal>=0.1f && reversal<=0.304f && restarted);
    }
    s.brightness=0; engine.renderPattern(s,left,right,now+16667);
    auto dark=a[0].corrected(left.gamma);
    assert(dark.r==0 && dark.g==0 && dark.b==0 && dark.w==0);
    // Mapping override is bounded, mirrored, and independent of brightness.
    State mapping; mapping.brightness=0;
    auto original=mapping.patternID;
    for(uint8_t color=0;color<4;++color) {
        assert(apply(mapping,{5,0,5,0,1,146,0,color})==0);
        engine.renderPattern(mapping,left,right,now+=16667);
        for(int i=0;i<147;++i) {
            auto pixel=a[i].corrected(left.gamma);
            bool lit=pixel.r || pixel.g || pixel.b || pixel.w;
            assert(lit==(i==146));
            for(int channel=0;channel<4;++channel) assert(a[i].col[channel]==b[i].col[channel]);
        }
        assert(a[146].col[color==0?3:color-1]==255);
    }
    auto before=mapping.bytes();
    assert(apply(mapping,{5,0,5,0,1,147,0,0})==5 && mapping.bytes()==before);
    assert(apply(mapping,{5,0,5,0,1,0,0,4})==5 && mapping.bytes()==before);
    assert(apply(mapping,{5,0,5,0,2,0,0,0})==5 && mapping.bytes()==before);
    assert(apply(mapping,{5,0,5,0,1,0,0})==3 && mapping.bytes()==before);
    assert(apply(mapping,{5,0,5,0,0,0,0,0})==0 && !mapping.adjusting && mapping.patternID==original);
    pattern(Wings::PatternID::Rainbow).render(left,0,0); auto first=a[0];
    pattern(Wings::PatternID::Rainbow).render(left,11.99999f,0);
    for(int channel=0;channel<4;++channel) assert(std::abs(int(first.col[channel])-a[0].col[channel])<=1);
    struct ColorCheck { PatternID id; uint16_t startColor; float seconds; };
    const ColorCheck colorChecks[]={
        {PatternID::Color,0x1008,0},
        {PatternID::Breathe,120,2.5f}, {PatternID::Heartbeat,0,0.16f},
        {PatternID::Rain,240,0.5f}, {PatternID::Sparkles,0x1008,0.08f}, {PatternID::Wobble,0x1008,0},
    };
    for(const auto& check:colorChecks) {
        const auto& effect=pattern(check.id);
        assert(effect.defaultColor==check.startColor);
        effect.renderWithColor(left,check.seconds,0,patternColorPixel(0x1009));
        bool lit=false;
        for(const auto& pixel:a) {
            assert(pixel.r==pixel.w && pixel.g==0 && pixel.b==0);
            lit |= pixel.r>0;
        }
        assert(lit);
    }
    std::vector<bool> seen(patternIDLimit,false);
    for(bool motionCatalog : {false,true}) {
        const char* bytes=catalog(motionCatalog);
        const size_t size=catalogSize(motionCatalog);
        const unsigned entries=motionCatalog?patternCount-basePatternCount:basePatternCount;
        assert(size<=512 && bytes[0]==5 && uint8_t(bytes[1])==entries);
        size_t offset=2;
        std::string previous;
        for(unsigned entry=0;entry<entries;++entry) {
            assert(offset+2<size);
            const auto id=uint8_t(bytes[offset++]);
            const auto flags=uint8_t(bytes[offset++]);
            assert(isSelectablePattern(id) && !seen[id] && isMotionPattern(id)==motionCatalog);
            seen[id]=true;
            assert(flags==(unsigned(pattern(id).mirrors)|(unsigned(pattern(id).hasSpeed)<<1) |
                           (unsigned(pattern(id).defaultColor!=noPatternColor)<<2)));
            const auto* end=static_cast<const char*>(std::memchr(bytes+offset,0,size-offset));
            assert(end);
            std::string name(bytes+offset,end);
            assert(name==pattern(id).name);
            if(!motionCatalog && entry==entries-3) assert(id==30);
            else if(!motionCatalog && entry==entries-2) assert(id==12);
            else if(!motionCatalog && entry==entries-1) assert(id==0);
            else { assert(previous.empty() || previous<name); previous=name; }
            offset=size_t(end-bytes)+1;
        }
        assert(offset==size);
    }
    for(uint16_t id=0;id<patternIDLimit;++id) assert(seen[id]==isSelectablePattern(id));
    std::cout << "Shared state/render tests passed\n";
}
