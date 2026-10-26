#include "Patterns.cpp"
#include "WingsState.h"
#include <cassert>
int main() {
    for(float shift : {-2.0f,0.0f,3.0f}) {
        assert(Wings::Wobble::intensity(shift)==0);
        assert(std::abs(Wings::Wobble::intensity(shift+0.165f)-0.5f)<0.00001f);
        assert(Wings::Wobble::intensity(shift+0.34f)==1);
        assert(Wings::Wobble::intensity(shift+0.66f)==1);
        assert(std::abs(Wings::Wobble::intensity(shift+0.835f)-0.5f)<0.00001f);
    }
    RGBWPixel pixels[288];
    RGBWCanvas canvas(pixels,288,255);
    Wings::Wobble wobble;
    for(unsigned frame=0;frame<600;++frame) {
        wobble.render(canvas,frame/60.0f,0);
        uint8_t darkest=255, brightest=0;
        for(const auto& pixel:pixels) {
            assert(pixel.r==0 && pixel.g==0 && pixel.b==0);
            const auto output=pixel.corrected(canvas.gamma);
            darkest=std::min(darkest,output.w);
            brightest=std::max(brightest,output.w);
        }
        assert(darkest==0 && brightest==255);
    }
    assert(Wings::State{}.patternID==static_cast<uint16_t>(Wings::PatternID::Wobble));
}
