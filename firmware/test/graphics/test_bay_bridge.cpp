#include "Patterns.cpp"
#include <cassert>
#include <cmath>
int main() {
    RGBWPixel leftPixels[288],rightPixels[288];
    RGBWCanvas left(leftPixels,288),right(rightPixels,288);
    const auto& effect=Wings::pattern(Wings::PatternID::BayBridge);
    assert(!effect.mirrors && effect.hasSpeed);
    bool differentWings=false,changing=false;
    effect.render(left,0,0); effect.render(right,0,1);
    for(unsigned index=0;index<288;++index) {
        assert(!leftPixels[index].r && !leftPixels[index].g && !leftPixels[index].b);
        differentWings|=leftPixels[index].w!=rightPixels[index].w;
    }
    effect.render(right,0.01f,0);
    for(unsigned index=0;index<288;++index)
        assert(std::abs(int(leftPixels[index].w)-int(rightPixels[index].w))<=2);
    effect.render(right,5,0);
    for(unsigned index=0;index<288;++index) changing|=leftPixels[index].w!=rightPixels[index].w;
    assert(differentWings && changing);
    for(float boundary: {-1.0f,0.0f,1.0f}) {
        const float before=Wings::perlin(boundary-0.0001f,0.37f,0.71f);
        const float after=Wings::perlin(boundary+0.0001f,0.37f,0.71f);
        assert(std::abs(before-after)<0.001f);
    }
    assert(Wings::catalogSize()<=512);
}
