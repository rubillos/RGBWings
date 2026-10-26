#include "Patterns.cpp"
#include <cassert>
#include <cmath>

int main() {
    Wings::Boing::Motion motion;
    motion.update(0,0);
    assert(std::abs(motion.barStart+0.1f-511.0f/1706)<0.00001f);
    const float arrival=motion.duration;
    motion.update(arrival,0);
    const float firstBounceDuration=motion.duration;
    motion.update(arrival+motion.compressionDuration,0);
    assert(motion.compressing);
    assert(std::abs(motion.barLength-0.05f)<0.00001f);
    assert(std::abs(motion.barStart+motion.barLength-1)<0.00001f);
    motion.update(arrival+firstBounceDuration+0.001f,0);
    assert(!motion.compressing && motion.direction==-1 && motion.bounce==1);
    assert(motion.barStart<0.8f);
    const float otherArrival=motion.phaseStart+motion.duration;
    motion.update(otherArrival,0);
    const float secondBounceDuration=motion.duration;
    motion.update(otherArrival+motion.compressionDuration,0);
    assert(motion.compressing && motion.barStart==0);
    assert(std::abs(motion.barLength-0.05f)<0.00001f);
    motion.update(otherArrival+secondBounceDuration+0.001f,0);
    assert(motion.direction==1 && motion.bounce==2);

    Wings::Boing::Motion independent;
    independent.update(0,1);
    Wings::Boing::Motion original;
    original.update(0,0);
    assert(independent.velocity!=original.velocity);
    for(unsigned frame=0;frame<60000;++frame) {
        motion.update(frame/60.0f,0);
        assert(motion.barStart>=-0.00001f);
        assert(motion.barStart+motion.barLength<=1.00001f);
        assert(motion.velocity>=0.76f && motion.velocity<=1.04f);
    }
    // Center velocity stays continuous through contact, compression, and release.
    Wings::Boing::Motion spring;
    spring.update(0,0);
    const float contact=spring.duration;
    spring.update(contact,0);
    const float peak=contact+spring.compressionDuration;
    const float release=contact+spring.duration;
    const float outgoing=spring.reboundVelocity;
    auto centerAt=[&](float seconds) {
        Wings::Boing::Motion sample;
        sample.update(0,0);
        sample.update(seconds,0);
        return sample.barStart+sample.barLength*0.5f;
    };
    constexpr float delta=0.0001f;
    for(float boundary : {contact,peak,release}) {
        const float before=(centerAt(boundary)-centerAt(boundary-delta))/delta;
        const float after=(centerAt(boundary+delta)-centerAt(boundary))/delta;
        assert(std::abs(before-after)<0.01f);
    }
    assert(std::abs((centerAt(peak+delta)-centerAt(peak-delta))/(2*delta))<0.01f);
    assert(std::abs((centerAt(release+delta)-centerAt(release))/delta+outgoing)<0.01f);
    RGBWPixel pixels[288];
    RGBWCanvas canvas(pixels,288);
    Wings::Boing effect;
    effect.render(canvas,0,0);
    float totalWhite=0;
    for(const auto& pixel:pixels) {
        assert(pixel.r==0 && pixel.g==0 && pixel.b==0);
        totalWhite+=pixel.w/255.0f;
    }
    assert(std::abs(totalWhite-288*0.2f)<0.02f);
    assert(!effect.mirrors && effect.hasSpeed);
    assert(Wings::pattern(Wings::PatternID::Boing).id==Wings::PatternID::Boing);
    assert(Wings::catalogSize()<=512);
}
