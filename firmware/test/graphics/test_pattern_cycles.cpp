#include "WingsState.h"
#include <cassert>

int main() {
    RGBWPixel leftPixels[16], rightPixels[16];
    RGBWCanvas left(leftPixels,16,255), right(rightPixels,16,255);
    Wings::State state;
    Wings::Engine engine;
    auto render=[&](uint32_t now) { return engine.renderPattern(state,left,right,now); };
    auto select=[&](Wings::PatternID pattern) {
        state.patternID=static_cast<uint16_t>(pattern);
        ++state.restart;
    };

    select(Wings::PatternID::Breathe);
    state.speed=200;
    assert(render(0));
    assert(!render(2499999));
    assert(render(2500000));
    assert(!render(2500001));

    state.adjusting=true;
    assert(!render(5000000));
    state.adjusting=false;
    assert(!render(5000001));
    assert(render(7500000));

    select(Wings::PatternID::Flash);
    assert(!render(8000000));
    assert(!render(8499999));
    assert(render(8500000));
    assert(!render(8500001));

    select(Wings::PatternID::Wobble);
    state.speed=100;
    assert(render(9000000));
    assert(!render(13900000));
    assert(render(16500000));
    assert(!render(16500001));

    select(Wings::PatternID::Off);
    assert(!render(17000000));
    assert(!render(18000000));
    select(Wings::PatternID::BayBridge);
    assert(!render(19000000));
    assert(!render(20000000));

    select(Wings::PatternID::Flash);
    assert(!engine.renderPattern(state,left,right,21000000,true));
    assert(!render(21500000));
    assert(render(22500000));
}
