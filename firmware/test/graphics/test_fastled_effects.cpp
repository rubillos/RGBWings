#include "Patterns.h"
#include <array>
#include <algorithm>
#include <cstdlib>
#include <cassert>
#include <cstring>
#include <vector>
int main() {
    using namespace Wings;
    assert(basePatternCount==30);
    assert(catalogSize()<=512);
    assert(!isSelectablePattern(retiredButterflyHeartbeatID));
    const auto* bytes=reinterpret_cast<const unsigned char*>(catalog());
    assert(bytes[0]==5 && bytes[1]==basePatternCount);
    size_t offset=2;
    std::array<bool,patternIDLimit> seen{};
    for(unsigned entry=0;entry<basePatternCount;++entry) {
        const unsigned id=bytes[offset++];
        assert(id<patternIDLimit && !isMotionPattern(id) && isSelectablePattern(id) && !seen[id]); seen[id]=true;
        const auto& effect=pattern(id);
        assert(bytes[offset++]==(unsigned(effect.mirrors) | (unsigned(effect.hasSpeed)<<1) |
                                 (unsigned(effect.defaultColor!=noPatternColor)<<2)));
        assert(std::strcmp(reinterpret_cast<const char*>(bytes+offset),effect.name)==0);
        offset+=std::strlen(effect.name)+1;
    }
    assert(offset==catalogSize());
    for(size_t count : {size_t(144),size_t(246),size_t(1)}) {
        std::vector<RGBWPixel> left(count),right(count);
        RGBWCanvas first(left.data(),count,255),second(right.data(),count,255);
        for(auto id : {PatternID::Pacifica,PatternID::TwinkleFox,PatternID::Lines}) {
            const auto& effect=pattern(id);
            assert(effect.hasSpeed);
            bool lit=false,independent=false,changed=false;
            std::vector<RGBWPixel> previous(count);
            for(unsigned frame=0;frame<600;++frame) {
                const float seconds=frame/60.0f;
                effect.render(first,seconds,0); effect.render(second,seconds,1);
                for(size_t index=0;index<count;++index) {
                    for(unsigned channel=0;channel<4;++channel) {
                        lit|=left[index].col[channel]>0;
                        independent|=left[index].col[channel]!=right[index].col[channel];
                        changed|=left[index].col[channel]!=previous[index].col[channel];
                        if(effect.mirrors) assert(left[index].col[channel]==right[index].col[channel]);
                    }
                    assert(!left[index].direct && !right[index].direct);
                }
                previous=left;
            }
            assert(lit && changed);
            if(!effect.mirrors && count>1) assert(independent);
            // Re-entering with reset simulation time must remain renderable.
            effect.render(first,0,0);
            effect.render(first,0,0);
        }
    }
    // Check actual LED drive after gamma at 50% brightness, through startup,
    // all four palettes and palette transitions (the old canvas-only check
    // allowed near-black hardware output to pass).
    std::vector<RGBWPixel> output(246);
    RGBWCanvas canvas(output.data(),output.size(),128);
    for(auto id : {PatternID::Pacifica,PatternID::TwinkleFox,PatternID::Lines}) {
        for(unsigned frame=0;frame<480;++frame) {
            const float seconds=frame*0.25f;
            pattern(id).render(canvas,seconds,0);
            unsigned total=0,visible=0,peak=0;
            for(const auto& pixel:output) {
                const auto physical=pixel.corrected(canvas.gamma);
                unsigned intensity=0;
                for(auto channel:physical.col) {
                    assert(channel<=128); // Normal brightness still applies.
                    intensity+=channel;
                }
                total+=intensity;
                visible+=intensity>=8;
                peak=std::max(peak,intensity);
            }
            assert(total>output.size()*8 && visible>=20 && peak>=24);
            // Pacifica should retain a visible ocean field even in its darkest
            // phase, rather than only showing occasional bright wave crests.
            if(id==PatternID::Pacifica)
                assert(total>output.size()*30 && visible>=200 && peak>=60);
        }
        canvas.setLEDBrightness(0);
        pattern(id).render(canvas,0,0);
        for(const auto& pixel:output)
            for(auto channel:pixel.corrected(canvas.gamma).col) assert(channel==0);
        canvas.setLEDBrightness(128);
    }

    assert(std::strcmp(pattern(PatternID::Lines).name,"Lines")==0);
    // Pacifica's Q8.8 wave tempos should drift smoothly, not oscillate several
    // times per second. Check final LED changes at 60 Hz over a full minute.
    std::vector<RGBWPixel> previous;
    for(unsigned frame=0;frame<3600;++frame) {
        pattern(PatternID::Pacifica).render(canvas,frame/60.0f,0);
        if(!previous.empty()) {
            unsigned difference=0;
            for(size_t index=0;index<output.size();++index) {
                const auto current=output[index].corrected(canvas.gamma);
                const auto last=previous[index].corrected(canvas.gamma);
                for(unsigned channel=0;channel<4;++channel)
                    difference+=unsigned(std::abs(int(current.col[channel])-int(last.col[channel])));
            }
            assert(difference<output.size()*2);
        }
        previous=output;
    }

}
