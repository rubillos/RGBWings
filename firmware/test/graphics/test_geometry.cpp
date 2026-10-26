#include "Patterns.cpp"
#include <cassert>
#include <cmath>

int main() {
    // The shared cache must rebuild when strip size changes and preserve the
    // original formulas, including zero LEDs and a single LED.
    for(size_t count : {size_t(0),size_t(1),size_t(144),size_t(288),size_t(143),size_t(0)}) {
        const auto& coordinates=Wings::geometry(count);
        assert(coordinates.size()==count);
        const auto* storage=coordinates.data();
        assert(Wings::geometry(count).data()==storage);
        for(size_t index=0;index<count;++index) {
            const float position=(float(index)+0.5f)/count;
            const float span=Wings::span(position);
            const float height=position<511.0f/1706?0.35f+0.65f*span:0.85f*span;
            const auto& pixel=coordinates[index];
            assert(pixel.position==position && pixel.span==span && pixel.height==height);
            assert(pixel.waveHeight==Wings::height(index,count));
            assert(pixel.circleHeight==std::sin(position*6.2831853f));
            assert(pixel.tideHeight==Wings::tideHeight(position));
            assert(pixel.radialPhase==std::sqrt(span*span+height*height)*16);
        }
    }
}
