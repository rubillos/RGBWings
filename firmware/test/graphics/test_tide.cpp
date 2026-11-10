#include "Patterns.cpp"
#include <cassert>
#include <cmath>

int main() {
    constexpr float count=147;
    auto near=[](float a,float b) { return std::abs(a-b)<0.00001f; };
    assert(near(Wings::tideHeight(0),0.089311f));
    assert(near(Wings::tideHeight(1),0.061f)); // End at N3.
    assert(near(Wings::tideHeight(68/count),0.978f)); // T13
    assert(near(Wings::tideHeight(75/count),0.825f)); // T13 to N12 midpoint.
    assert(near(Wings::tideHeight(81.5f/count),0.672f+0.306f/28));
    assert(near(Wings::tideHeight(82.5f/count),0.849f-0.303f/28)); // Jump to T12.
    assert(near(Wings::tideHeight(82.5f/count,true),0.919f-0.198f/28));
    // Equal heights on the upper and lower edges receive the same fill.
    const float upper=(0.825f-0.089311f)/(0.978f-0.089311f)*68/count;
    assert(near(Wings::tideHeight(upper),Wings::tideHeight(75/count)));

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
