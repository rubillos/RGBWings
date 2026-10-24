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
    assert(s.patternID==1 && s.bytes()[0]==5);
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
    reject({5,0,1,0,12,0},6); reject({5,0,3,0,201,0},5);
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
        if(pattern(id).mirrors) assert(!different);
        else assert(different);
        if(id!=8) assert(animated==pattern(id).hasSpeed);
        else {
            bool sawFlash=false, sawDark=false;
            for(int frame=0;frame<360;++frame) {
                pattern(8).render(left,float(frame)/60,0);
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
    // Detect pulse launches at the tip over multiple schedule repetitions.
    bool tipWasLit=false;
    float lastLaunch=0, shortest=2, longest=0;
    unsigned launches=0;
    for(int sample=0;sample<100000;++sample) {
        float t=sample/1000.0f;
        pattern(8).render(left,t,0);
        bool tipLit=a[71].w>0 || a[72].w>0;
        if(tipLit && !tipWasLit) {
            float interval=t-lastLaunch;
            assert(interval>=0.298f && interval<=1.002f);
            shortest=std::min(shortest,interval); longest=std::max(longest,interval);
            lastLaunch=t; ++launches;
        }
        tipWasLit=tipLit;
    }
    assert(launches>100 && longest-shortest>0.3f);
    // Campfire's four roots evolve independently and reset deterministically.
    pattern(11).render(left,0,0); pattern(11).render(right,0,1);
    unsigned totals[4]{};
    bool differentEdges=false;
    for(int frame=1;frame<=600;++frame) {
        pattern(11).render(left,frame/60.0f,0);
        pattern(11).render(right,frame/60.0f,1);
        for(int i=0;i<72;++i) {
            totals[0]+=a[i].r+a[i].w; totals[1]+=a[143-i].r+a[143-i].w;
            totals[2]+=b[i].r+b[i].w; totals[3]+=b[143-i].r+b[143-i].w;
            differentEdges |= a[i].r!=a[143-i].r || a[i].w!=a[143-i].w;
        }
    }
    for(auto total:totals) assert(total>0);
    assert(differentEdges && totals[0]!=totals[2] && totals[1]!=totals[3]);
    pattern(11).render(left,0,0);
    for(auto& pixel:a) assert(pixel.r==0 && pixel.g==0 && pixel.b==0 && pixel.w==0);
    // Small/odd strip sizes and a long pause stay bounded and in range.
    for(size_t count:{size_t(1),size_t(3),size_t(145)}) {
        std::vector<RGBWPixel> pixels(count); RGBWCanvas canvas(pixels.data(),count);
        pattern(11).render(canvas,0,0);
        pattern(11).render(canvas,1000,0);
    }
    // Red roots gain orange/yellow/white as flames rise inward on both edges.
    for(unsigned wing=0;wing<2;++wing) {
        for(int sample=0;sample<60;++sample) {
            pattern(6).render(left,sample/20.0f,wing);
            assert(a[0].r==255 && a[143].r==255);
            assert(a[0].g==0 && a[0].w==0 && a[143].g==0 && a[143].w==0);
            assert(a[71].g>a[0].g && a[72].g>a[143].g);
        }
    }
    bool orange=false,yellow=false,white=false;
    unsigned whiteFrames=0;
    for(int frame=0;frame<1200;++frame) {
        pattern(6).render(left,frame/60.0f,0);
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
        pattern(7).render(left,0.08f,wing);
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
        pattern(9).render(left,0,wing);
        float previous=centroid();
        assert(previous>=36 && previous<=108);
        float direction=0, reversal=0;
        bool restarted=false;
        for(int sample=1;sample<1500;++sample) {
            float t=sample/500.0f;
            pattern(9).render(left,t,wing);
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
        pattern(10).render(left,t,0);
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
    pattern(1).render(left,0,0); auto first=a[0];
    pattern(1).render(left,11.99999f,0);
    for(int channel=0;channel<4;++channel) assert(std::abs(int(first.col[channel])-a[0].col[channel])<=1);
    assert(strlen(catalog())<512);
    std::cout << catalog() << '\n' << "Shared state/render tests passed\n";
}
