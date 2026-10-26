#include "Patterns.cpp"
#include <cassert>
#include <cmath>
#include <vector>

int main() {
    // Check cached angle addition against the original curtain equations,
    // across both wings, strip sizes, time jumps, and overlapping hue sectors.
    for(size_t count : {size_t(144),size_t(246),size_t(288)}) {
        std::vector<RGBWPixel> pixels(count);
        RGBWCanvas canvas(pixels.data(),count);
        for(unsigned wing=0;wing<2;++wing) {
            for(float seconds : {0.0f,0.1f,1.0f,12.5f,100.0f,1000.0f}) {
                Wings::pattern(Wings::PatternID::NorthernLights).render(canvas,seconds,wing);
                for(size_t index=0;index<count;++index) {
                    const float position=(float(index)+0.5f)/count;
                    const float radius=Wings::span(position);
                    const float horizontal=(wing?1:-1)*radius;
                    const float vertical=position<511.0f/1706?0.35f+0.65f*radius:0.85f*radius;
                    const float brightness=0.15f+0.85f*Wings::square(0.5f+0.5f*
                        std::sin(horizontal*7+std::sin(vertical*3+seconds/3)-seconds/2));
                    const float hue=145+110*(0.5f+0.5f*std::sin(horizontal*3+vertical*2+seconds/5));
                    const auto expected=RGBWPixel::fromHSV(Wings::unit(hue/360)*360,1,brightness);
                    for(unsigned channel=0;channel<4;++channel)
                        assert(std::abs(int(pixels[index].col[channel])-int(expected.col[channel]))<=1);
                }
            }
        }
    }
}
