#include "Patterns.cpp"
#include <cassert>
#include <cmath>

int main() {
    // Compare the optimized renderer against the original pixel-by-pixel formula,
    // including overlapping stars, both wings, and changes in simulation time.
    for(size_t count : {size_t(144),size_t(246),size_t(288)}) {
        std::vector<RGBWPixel> pixels(count);
        RGBWCanvas canvas(pixels.data(),count);
        for(unsigned wing=0;wing<2;++wing) {
            for(float seconds : {0.0f,0.1f,1.0f,12.5f,100.0f,1000.0f}) {
                Wings::pattern(Wings::PatternID::TwinkleConstellation).render(canvas,seconds,wing);
                for(size_t index=0;index<count;++index) {
                    float brightness=0;
                    const float position=(float(index)+0.5f)/count;
                    for(unsigned star=0;star<16;++star) {
                        const auto seed=Wings::hash(star+wing*101+301);
                        const float center=float(seed%10000)/10000;
                        const float pulse=0.5f+0.5f*std::sin(seconds*(0.4f+star*0.03f)+seed%100);
                        brightness=std::max(brightness,Wings::softSpot(position-center,0.012f)*
                            (0.15f+0.85f*std::pow(pulse,3.0f)));
                    }
                    const auto expected=Wings::scaled(RGBWPixel(15,30,60,255),brightness);
                    for(unsigned channel=0;channel<4;++channel)
                        assert(std::abs(int(pixels[index].col[channel])-int(expected.col[channel]))<=1);
                }
            }
        }
    }
}
