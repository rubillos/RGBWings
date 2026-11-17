#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace Wings {
class BatteryRuntime {
public:
    static constexpr uint16_t unavailable=UINT16_MAX;

    void sample(float leftAmps, float rightAmps, uint32_t elapsedMicros) {
        latest={leftAmps,rightAmps};
        // A long pause ages the history, but only the end of it has a measurement.
        const uint32_t observed=std::min<uint32_t>(elapsedMicros,100000);
        const uint32_t gap=elapsedMicros-observed;
        if(gap>=windowSeconds*microsPerSecond) {
            history={};
            head=0;
            offset=0;
        } else {
            advance(gap,false);
        }
        advance(observed,true);
    }

    uint16_t minutes(uint8_t leftPercent, uint8_t rightPercent) const {
        const auto left=minutesForBattery(0,leftPercent);
        const auto right=minutesForBattery(1,rightPercent);
        if(left==unavailable || right==unavailable) return unavailable;
        return std::min(left,right);
    }

private:
    static constexpr unsigned windowSeconds=15;
    static constexpr uint32_t microsPerSecond=1000000;
    static constexpr float capacityAh=6.6f;
    struct Observation { float ampSeconds=0, seconds=0; };
    std::array<std::array<Observation,2>,windowSeconds+1> history{};
    std::array<float,2> latest{NAN,NAN};
    unsigned head=0;
    uint32_t offset=0;

    void advance(uint32_t elapsed, bool measured) {
        while(elapsed>0) {
            const uint32_t step=std::min(elapsed,microsPerSecond-offset);
            const float seconds=step/float(microsPerSecond);
            if(measured) {
                for(unsigned wing=0; wing<latest.size(); ++wing) {
                    if(!std::isfinite(latest[wing])) continue;
                    auto& sample=history[head][wing];
                    sample.ampSeconds+=std::max(0.0f,latest[wing])*seconds;
                    sample.seconds+=seconds;
                }
            }
            elapsed-=step;
            offset+=step;
            if(offset==microsPerSecond) {
                head=(head+1)%history.size();
                history[head]={};
                offset=0;
            }
        }
    }

    uint16_t minutesForBattery(unsigned wing, uint8_t percent) const {
        if(percent>100 || !std::isfinite(latest[wing]) || latest[wing]<0) return unavailable;

        const unsigned oldest=(head+1)%history.size();
        float ampSeconds=0, seconds=0;
        for(unsigned index=0; index<history.size(); ++index) {
            const auto& sample=history[index][wing];
            // Prorate the oldest bucket as the window boundary moves through it.
            const float weight=index==oldest ? 1.0f-offset/float(microsPerSecond) : 1.0f;
            ampSeconds+=sample.ampSeconds*weight;
            seconds+=sample.seconds*weight;
        }
        if(ampSeconds<=0 || seconds<=0) return unavailable;
        const float remainingAh=capacityAh*(percent/100.0f);
        const float averageAmps=ampSeconds/seconds;
        const float remainingMinutes=60.0f*remainingAh/averageAmps;
        return uint16_t(std::min(float(unavailable-1),std::round(remainingMinutes)));
    }
};
}
