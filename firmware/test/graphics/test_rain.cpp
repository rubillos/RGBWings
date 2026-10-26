#include "Patterns.cpp"
#include <cassert>
#include <cmath>

int main() {
    for(auto id : {Wings::PatternID::Rain,Wings::PatternID::Embers}) {
        const bool rising=id==Wings::PatternID::Embers;
        for(size_t count : {size_t(144),size_t(246),size_t(288)}) {
            std::vector<RGBWPixel> pixels(count);
            RGBWCanvas canvas(pixels.data(),count);
            for(unsigned wing=0;wing<2;++wing) {
                for(float seconds : {0.0f,0.1f,1.0f,12.5f,100.0f,1000.0f}) {
                    Wings::pattern(id).render(canvas,seconds,wing);
                    for(size_t index=0;index<count;++index) {
                        const float position=(float(index)+0.5f)/count;
                        const float radius=Wings::span(position);
                        const float height=position<511.0f/1706?0.35f+0.65f*radius:0.85f*radius;
                        float brightness=0;
                        for(unsigned point=0;point<12;++point) {
                            const auto seed=Wings::hash(point+wing*101+73);
                            const float phase=Wings::unit(seconds*(rising?0.18f:0.65f)+float(seed%1000)/1000);
                            const float edge=(seed&1)?0.75f:0.15f;
                            const float path=rising?phase:1-phase;
                            const float spot=Wings::softSpot(height-path,rising?0.14f:0.16f)*
                                Wings::softSpot(position-edge,0.3f);
                            brightness=std::max(brightness,spot*(rising?1-phase*phase:1));
                        }
                        if(rising) brightness=std::min(1.0f,brightness*2.5f);
                        const auto expected=RGBWPixel::fromHSV(rising?15:210,1,brightness);
                        for(unsigned channel=0;channel<4;++channel)
                            assert(pixels[index].col[channel]==expected.col[channel]);
                    }
                }
            }
        }
    }
}
