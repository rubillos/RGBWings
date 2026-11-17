#include "CurrentLimiter.h"
#include "BatteryRuntime.h"
#include <cassert>
#include <cmath>
#include <limits>
void checkBatteryRuntime() {
    Wings::BatteryRuntime runtime;
    const float missing=std::numeric_limits<float>::quiet_NaN();
    assert(runtime.minutes(100,100)==Wings::BatteryRuntime::unavailable);
    for(int sample=0; sample<150; ++sample) runtime.sample(1,2,100000);
    assert(runtime.minutes(50,75)==149); // Right pack limits despite its higher charge.
    assert(runtime.minutes(25,100)==99);
    assert(runtime.minutes(0,100)==0);
    assert(runtime.minutes(255,100)==Wings::BatteryRuntime::unavailable);
    for(int sample=0; sample<75; ++sample) runtime.sample(3,1,100000);
    assert(runtime.minutes(100,100)==198); // Half the window is at each load.
    for(int sample=0; sample<75; ++sample) runtime.sample(3,1,100000);
    assert(runtime.minutes(100,100)==132); // Old load has aged out.
    runtime.sample(missing,1,100000);
    assert(runtime.minutes(100,100)==Wings::BatteryRuntime::unavailable);
    runtime.sample(-1,1,100000);
    assert(runtime.minutes(100,100)==Wings::BatteryRuntime::unavailable);
    runtime.sample(1,1,16000000);
    assert(runtime.minutes(100,100)==396); // A pause expires the old samples.
}

int main() {
    checkBatteryRuntime();
    CurrentLimiter limiter;
    assert(limiter.update(2,1,0.02f)==1);
    assert(std::fabs(limiter.leftAverage-2)<0.001f);
    float reduced=limiter.update(6,1,0.02f);
    assert(reduced<1 && limiter.leftLimit.throttling);
    float held=limiter.scale;
    assert(limiter.update(std::numeric_limits<float>::quiet_NaN(),1,1)==held);
    // Charging must not throttle brightness, even at large reverse currents.
    CurrentLimiter charging;
    for(int i=0;i<300;++i) charging.update(-6,-4,1);
    assert(charging.valid && charging.scale==1);
    assert(charging.leftAverage==0 && charging.rightAverage==0);
    assert(charging.leftLimit.limit==3 && charging.rightLimit.limit==3);
    CurrentLimiter mixed;
    mixed.update(4,-6,1);
    assert(mixed.scale<1 && mixed.rightAverage==0);
    mixed.update(-4,2,1);
    assert(std::fabs(mixed.leftAverage-2)<0.001f); // No signed cancellation.
    assert(std::fabs(mixed.rightAverage-1)<0.001f);
    float beforeInvalid=mixed.scale;
    assert(mixed.update(-1,std::numeric_limits<float>::infinity(),1)==beforeInvalid);
    CurrentLimiter rolling;
    for(int i=0;i<300;++i) rolling.update(2.6f,1.0f,1);
    assert(rolling.leftLimit.throttling && std::fabs(rolling.leftLimit.limit-1.8f)<0.001f);
    assert(std::fabs(rolling.leftAverage-2.6f)<0.001f);
    for(int i=0;i<30;++i) rolling.update(1.8f,1,1);
    assert(rolling.leftLimit.throttling); // Hysteresis: still above 2.3 A.
    for(int i=0;i<270;++i) rolling.update(1.8f,1,1);
    assert(!rolling.leftLimit.throttling && std::fabs(rolling.leftAverage-1.8f)<0.001f);
    for(int i=0;i<30000;++i) rolling.update(1,2,0.02f);
    assert(std::fabs(rolling.leftAverage-1)<0.01f);
    assert(std::fabs(rolling.rightAverage-2)<0.01f);
    assert(rolling.leftLimit.limit==3);
    CurrentLimiter separate;
    for(int i=0;i<30;++i) separate.update(2.6f,1,1);
    assert(separate.leftLimit.limit<2 && separate.rightLimit.limit==3);
    assert(separate.leftLimit.throttling && !separate.rightLimit.throttling);
    assert(separate.scale==std::min(separate.leftLimit.scale,separate.rightLimit.scale));
    CurrentLimiter reverse;
    for(int i=0;i<30;++i) reverse.update(1,2.6f,1);
    assert(reverse.rightLimit.limit==separate.leftLimit.limit);
    assert(reverse.leftLimit.limit==3 && reverse.scale==separate.scale);
    // Instantaneous right overload must use its own 3 A ceiling, even when
    // the left ceiling is 1.8 A (left current is safely below that ceiling).
    separate.update(1,4,0.02f);
    assert(std::fabs(separate.rightLimit.scale-separate.scale)<0.00001f);
}
