#include "Patterns.cpp"
#include <cassert>
#include <cmath>

int main() {
    constexpr float perimeter=1706;
    auto near=[](float a,float b) { return std::abs(a-b)<0.00001f; };
    assert(near(Wings::tideHeight(0),0.089311f));
    assert(near(Wings::tideHeight(1),0.089311f));
    assert(near(Wings::tideHeight(511/perimeter),0.978f)); // T13
    assert(near(Wings::tideHeight(652/perimeter),0.672f)); // N12
    assert(near(Wings::tideHeight(746/perimeter),0.849f)); // T12 rises again
    assert(near(Wings::tideHeight((511+70.5f)/perimeter),0.825f));
    // Upper edge and a feather edge at the same height receive the same fill.
    const float upper=(0.825f-0.089311f)/(0.978f-0.089311f)*511/perimeter;
    assert(near(Wings::tideHeight(upper),Wings::tideHeight(581.5f/perimeter)));

    // Every turn, including full-cycle boundaries and hue wraparound,
    // must retain the color reached by the previous sweep on both wings.
    constexpr size_t pixelCount=288;
    RGBWPixel before[pixelCount], after[pixelCount];
    RGBWCanvas beforeCanvas(before,pixelCount), afterCanvas(after,pixelCount);
    for(unsigned wing=0;wing<2;++wing) {
        for(unsigned turn=1;turn<=24;++turn) {
            const float seconds=turn*5.0f;
            Wings::pattern(Wings::PatternID::ColorTide).render(beforeCanvas,seconds-0.001f,wing);
            Wings::pattern(Wings::PatternID::ColorTide).render(afterCanvas,seconds,wing);
            for(size_t index=0;index<pixelCount;++index)
                for(unsigned channel=0;channel<4;++channel)
                    assert(std::abs(int(before[index].col[channel])-int(after[index].col[channel]))<=1);
        }
    }
}
