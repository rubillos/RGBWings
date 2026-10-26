#include "Patterns.cpp"
#include <cassert>
#include <cmath>
int main() {
    Wings::FlowField effect;
    RGBWPixel leftPixels[288],rightPixels[288];
    RGBWCanvas left(leftPixels,288),right(rightPixels,288);
    bool lit=false,different=false;
    for(unsigned frame=0;frame<180;++frame) {
        const float seconds=frame/60.0f;
        effect.render(left,seconds,0);
        const auto field=effect.field;
        const float simulationTime=effect.simulationTime;
        effect.render(right,seconds,1);
        assert(effect.simulationTime==simulationTime);
        for(unsigned index=0;index<Wings::FlowField::cells;++index) {
            assert(effect.field[index].red==field[index].red);
            assert(std::isfinite(field[index].red) && field[index].red>=0 && field[index].red<=255);
        }
        for(unsigned index=0;index<288;++index) {
            assert(std::min({leftPixels[index].r,leftPixels[index].g,leftPixels[index].b})==0);
            lit|=leftPixels[index].r || leftPixels[index].g || leftPixels[index].b;
            different|=leftPixels[index].r!=rightPixels[index].r;
        }
    }
    assert(lit && different);
    effect.render(left,0,0);
    Wings::FlowField fresh;
    fresh.render(right,0,0);
    for(unsigned index=0;index<288;++index) for(unsigned channel=0;channel<4;++channel)
        assert(leftPixels[index].col[channel]==rightPixels[index].col[channel]);
    effect.render(left,1000,0); // Bounded catch-up must leave finite output.
    assert(effect.simulationTime==1000);
    assert(Wings::catalogSize()<=512 && Wings::pattern(Wings::PatternID::FlowField).hasSpeed);
}
