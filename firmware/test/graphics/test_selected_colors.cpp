#include "Patterns.cpp"
#include <cassert>

int main() {
    assert(Wings::catalogSize()<=512 && Wings::catalogSize(true)<=512);
    assert(!Wings::isMotionPattern(static_cast<uint16_t>(Wings::PatternID::Color)));
    assert(!Wings::pattern(Wings::PatternID::Color).hasSpeed);
    for(auto id: {Wings::PatternID::Color,Wings::PatternID::BayBridge,Wings::PatternID::Boing,Wings::PatternID::Flash,
                  Wings::PatternID::TwinkleConstellation,Wings::PatternID::Wave}) {
        const auto& effect=Wings::pattern(id);
        const bool defaultsToBlue=id==Wings::PatternID::Wave;
        assert(effect.defaultColor==(defaultsToBlue?240:(Wings::patternColorChannels|8)));
        RGBWPixel defaultPixels[147],selectedPixels[147];
        RGBWCanvas defaults(defaultPixels,147),selected(selectedPixels,147);
        for(float seconds: {0.0f,0.2f,0.55f,1.2f,2.7f}) {
            for(unsigned wing=0;wing<2;++wing) {
                effect.render(defaults,seconds,wing);
                effect.renderWithColor(selected,seconds,wing,RGBWPixel(255,0,255,0));
                for(unsigned index=0;index<147;++index) {
                    const auto& pixel=defaultPixels[index];
                    assert(pixel.r==0 && pixel.g==0);
                    assert(defaultsToBlue?pixel.w==0:pixel.b==0);
                    const auto intensity=defaultsToBlue?pixel.b:pixel.w;
                    if(id==Wings::PatternID::Color) assert(intensity==255);
                    assert(selectedPixels[index].r==intensity);
                    assert(selectedPixels[index].b==intensity);
                    assert(selectedPixels[index].g==0 && selectedPixels[index].w==0);
                }
                effect.renderWithColor(selected,seconds,wing,colorBlack);
                for(const auto& pixel:selectedPixels)
                    assert(pixel.r==0 && pixel.g==0 && pixel.b==0 && pixel.w==0);
            }
        }
    }
}
