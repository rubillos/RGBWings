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
    assert(s.patternID==static_cast<uint16_t>(PatternID::Wobble) && s.bytes()[0]==5);
    assert(apply(s,{5,7,2,0,128})==0 && s.brightness==128);
    for(uint8_t id=0;id<patternCount;++id) {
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
    reject({5,0,1,0,uint8_t(patternCount),0},6); reject({5,0,3,0,201,0},5);
    reject({5,0,3,0,9,0},5);
    for(int id=0;id<256;++id) for(size_t n=0;n<=20;++n) {
        uint8_t d[20]={5,0,uint8_t(id)}; State t; auto before=t.bytes();
        if(t.apply(d,n)!=0) assert(t.bytes()==before);
    }
    RGBWPixel a[144],b[144]; RGBWCanvas left(a,144),right(b,144); Engine engine;
    uint32_t now=0;
    for(uint8_t id=0;id<patternCount;++id) {
        apply(s,{5,0,1,0,id,0}); s.brightness=255;
        engine.render(s,left,right,now+=16667);
        auto initial=std::array<RGBWPixel,144>{}; std::copy(a,a+144,initial.begin());
        engine.render(s,left,right,now+=500000);
        bool different=false, animated=false;
        for(int i=0;i<144;++i) {
            for(int channel=0;channel<4;++channel) {
                different |= a[i].col[channel]!=b[i].col[channel];
                animated |= a[i].col[channel]!=initial[i].col[channel];
            }
            if(id==0) assert(a[i].r==0 && a[i].g==0 && a[i].b==0 && a[i].w==0);
            if(id==2) assert(a[i].w>0 && a[i].r==0);
        }
        // Slow effects can have quiet intervals: observe a full cycle rather
        // than requiring every effect to change at the half-second sample.
        if(id>=13) {
            for(unsigned frame=1;frame<=240;++frame) {
                pattern(id).render(left,float(frame)/20,0);
                pattern(id).render(right,float(frame)/20,1);
                for(size_t i=0;i<144;++i) for(unsigned channel=0;channel<4;++channel) {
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
                        assert(pixel.r==pixel.w && pixel.g==pixel.w && pixel.b==pixel.w);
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
        std::vector<RGBWPixel> pixels(1706);
        RGBWCanvas canvas(pixels.data(),pixels.size());
        for(size_t upper:{size_t(127),size_t(383),size_t(510)}) {
            float radius=(float(upper)+0.5f)/511;
            float arrival=(radius+0.14f)/3;
            // Corresponding location on the return edge.
            size_t lower=size_t(1706-radius*1195);
            pattern(Wings::PatternID::Heartbeat).render(canvas,arrival,0);
            assert(pixels[upper].r>=254 && pixels[lower].r>=250);
            if(upper==127) assert(pixels[510].r==0); // Has not reached the tip.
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
        assert(pixels[255].r>pixels[280].r && pixels[280].r>pixels[310].r);
    }
    // Align covers every measured edge, with solid, distinct bright colors.
    {
        constexpr unsigned edges[]={511,141,94,134,77,113,38,116,42,95,
                                    34,47,23,31,18,34,25,22,16,20,
                                    16,13,13,13,11,9};
        for(size_t count:{size_t(1706),size_t(144),size_t(288)}) {
            std::vector<RGBWPixel> pixels(count);
            RGBWCanvas canvas(pixels.data(),count);
            pattern(Wings::PatternID::Align).render(canvas,0,0);
            unsigned start=0;
            std::vector<RGBWPixel> colors;
            for(auto edge:edges) {
                size_t first=(size_t(start)*count+853)/1706;
                start+=edge;
                size_t end=(size_t(start)*count+853)/1706;
                assert(end>first);
                auto color=pixels[first];
                assert(std::max({color.r,color.g,color.b,color.w})==255 && !color.direct);
                for(const auto& other:colors)
                    assert(std::memcmp(color.col,other.col,4)!=0);
                colors.push_back(color);
                for(size_t pixel=first;pixel<end;++pixel)
                    assert(std::memcmp(pixels[pixel].col,color.col,4)==0);
            }
            assert(start==1706 && pixels[0].w==255);
            auto initial=pixels;
            pattern(Wings::PatternID::Align).render(canvas,17,1);
            for(size_t pixel=0;pixel<count;++pixel)
                assert(std::memcmp(pixels[pixel].col,initial[pixel].col,4)==0);
        }
    }
    // Every feather lights its complete measured border, one at a time,
    // in order; the last root feather wraps back to the tip.
    const unsigned featherLengths[]={282,228,190,154,137,81,54,52,47,36,29,26,20};
    unsigned totalLength=370;
    for(auto length:featherLengths) totalLength+=length;
    for(size_t count:{size_t(totalLength),size_t(144),size_t(288)}) {
        std::vector<RGBWPixel> pixels(count);
        RGBWCanvas canvas(pixels.data(),count);
        unsigned start=370;
        for(unsigned step=0;step<=13;++step) {
            unsigned feather=step%13;
            if(step==13) start=370;
            pattern(Wings::PatternID::FeatherTest).render(canvas,step*0.5f,0);
            size_t first=(size_t(start)*count+totalLength/2)/totalLength;
            size_t end=(size_t(start+featherLengths[feather])*count+totalLength/2)/totalLength;
            for(size_t i=0;i<count;++i) {
                assert(pixels[i].w==((i>=first && i<end)?255:0));
                assert(!pixels[i].r && !pixels[i].g && !pixels[i].b && !pixels[i].direct);
            }
            start+=featherLengths[feather];
        }
    }
    // Detect pulse launches at the tip over multiple schedule repetitions.
    bool tipWasLit=false;
    float lastLaunch=0, shortest=2, longest=0;
    unsigned launches=0;
    for(int sample=0;sample<100000;++sample) {
        float t=sample/1000.0f;
        pattern(Wings::PatternID::Flash).render(left,t,0);
        bool tipLit=a[71].w>0 || a[72].w>0;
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
        flashEngine.render(flashState,left,right,1000000);
        flashEngine.render(flashState,left,right,1499000);
        for(const auto& pixel:a) assert(pixel.w==0);
        flashEngine.render(flashState,left,right,1500000);
        assert(a[71].w>0 && b[71].w>0);
        flashEngine.render(flashState,left,right,1600000);
        assert(std::abs(flashEngine.phase-0.1*speed/100)<0.00001);
    }
    // Campfire's four roots evolve independently and reset deterministically.
    pattern(Wings::PatternID::Campfire).render(left,0,0); pattern(Wings::PatternID::Campfire).render(right,0,1);
    unsigned totals[4]{};
    bool differentEdges=false;
    for(int frame=1;frame<=600;++frame) {
        pattern(Wings::PatternID::Campfire).render(left,frame/60.0f,0);
        pattern(Wings::PatternID::Campfire).render(right,frame/60.0f,1);
        for(int i=0;i<72;++i) {
            totals[0]+=a[i].r+a[i].w; totals[1]+=a[143-i].r+a[143-i].w;
            totals[2]+=b[i].r+b[i].w; totals[3]+=b[143-i].r+b[143-i].w;
            differentEdges |= a[i].r!=a[143-i].r || a[i].w!=a[143-i].w;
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
            assert(a[0].r==255 && a[143].r==255);
            assert(a[0].g==0 && a[0].w==0 && a[143].g==0 && a[143].w==0);
            assert(a[71].g>a[0].g && a[72].g>a[143].g);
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
        for(int i=0;i<144;++i) {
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
    float previousHeight=2;
    for(float t:{0.3f,1.5f,2.7f}) {
        pattern(Wings::PatternID::Flap).render(left,t,0);
        float total=0,weighted=0;
        for(int i=0;i<144;++i) {
            float weight=a[i].b;
            total+=weight; weighted+=weight*std::sin((i+0.5f)/144*6.2831853f);
        }
        assert(total>0 && weighted/total<previousHeight);
        previousHeight=weighted/total;
    }

    s.brightness=0; engine.render(s,left,right,now+16667);
    auto dark=a[0].corrected(left.gamma);
    assert(dark.r==0 && dark.g==0 && dark.b==0 && dark.w==0);
    // Mapping override is bounded, mirrored, and independent of brightness.
    State mapping; mapping.brightness=0;
    auto original=mapping.patternID;
    for(uint8_t color=0;color<4;++color) {
        assert(apply(mapping,{5,0,5,0,1,143,0,color})==0);
        engine.render(mapping,left,right,now+=16667);
        for(int i=0;i<144;++i) {
            auto pixel=a[i].corrected(left.gamma);
            bool lit=pixel.r || pixel.g || pixel.b || pixel.w;
            assert(lit==(i==143));
            for(int channel=0;channel<4;++channel) assert(a[i].col[channel]==b[i].col[channel]);
        }
        assert(a[143].col[color==0?3:color-1]==255);
    }
    auto before=mapping.bytes();
    assert(apply(mapping,{5,0,5,0,1,144,0,0})==5 && mapping.bytes()==before);
    assert(apply(mapping,{5,0,5,0,1,0,0,4})==5 && mapping.bytes()==before);
    assert(apply(mapping,{5,0,5,0,2,0,0,0})==5 && mapping.bytes()==before);
    assert(apply(mapping,{5,0,5,0,1,0,0})==3 && mapping.bytes()==before);
    assert(apply(mapping,{5,0,5,0,0,0,0,0})==0 && !mapping.adjusting && mapping.patternID==original);
    pattern(Wings::PatternID::Rainbow).render(left,0,0); auto first=a[0];
    pattern(Wings::PatternID::Rainbow).render(left,11.99999f,0);
    for(int channel=0;channel<4;++channel) assert(std::abs(int(first.col[channel])-a[0].col[channel])<=1);
    assert(catalogSize()<=512);
    assert(uint8_t(catalog()[1])==patternCount);
    size_t offset=2;
    std::vector<bool> seen(patternCount,false);
    std::string previous;
    for(unsigned n=0;n<patternCount;++n) {
        assert(offset+2<catalogSize());
        auto id=uint8_t(catalog()[offset++]);
        auto flags=uint8_t(catalog()[offset++]);
        assert(id<patternCount && !seen[id]); seen[id]=true;
        assert(flags==(unsigned(pattern(id).mirrors)|(unsigned(pattern(id).hasSpeed)<<1)));
        const auto* end=static_cast<const char*>(std::memchr(catalog()+offset,0,catalogSize()-offset));
        assert(end);
        std::string name(catalog()+offset,end);
        assert(name==pattern(id).name);
        if(n==patternCount-3) assert(id==30);
        else if(n==patternCount-2) assert(id==12);
        else if(n==patternCount-1) assert(id==0);
        else { assert(previous.empty() || previous<name); previous=name; }
        offset=size_t(end-catalog())+1;
    }
    assert(offset==catalogSize());
    std::cout << catalogSize() << '\n' << "Shared state/render tests passed\n";
}
