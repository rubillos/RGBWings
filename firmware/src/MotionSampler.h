#pragma once
#include "Patterns.h"
#include <algorithm>
#include <cmath>

namespace Wings {
// Both IMUs supply acceleration in g and angular velocity in rad/s, with
// +X right, +Y up, +Z rearward. Keep filtering identical on both devices.
class MotionSampler {
    uint32_t lastGood=0;
    bool haveSample=false;
    float up[3]{};
    MotionInput latest;
public:
    template<class ReadAxes>
    MotionInput sample(uint32_t now, ReadAxes readAxes) {
        const uint32_t elapsed=now-lastGood;
        if(haveSample && elapsed<10000) return latest;

        float accel[3], gyro[3];
        if(!readAxes(accel,gyro)) return haveSample && elapsed<100000 ? latest : Wings::MotionInput{};
        const float magnitude=std::sqrt(accel[0]*accel[0]+accel[1]*accel[1]+accel[2]*accel[2]);
        if(magnitude<0.05f && (!haveSample || elapsed>=100000)) return {};

        // Board axes as seen from behind: +X right, +Y up, +Z rearward.
        // +Z rotation raises the right wing; +Y rotation brings it forward.
        if(!haveSample || elapsed>=100000) {
            for(unsigned axis=0;axis<3;++axis) up[axis]=accel[axis]/magnitude;
        } else {
            const float dt=elapsed*1e-6f;
            // Rotate the previous up vector into the new body frame, then slowly
            // correct from acceleration when its magnitude is close to gravity.
            const float rotated[]={
                up[0]+dt*(up[1]*gyro[2]-up[2]*gyro[1]),
                up[1]+dt*(up[2]*gyro[0]-up[0]*gyro[2]),
                up[2]+dt*(up[0]*gyro[1]-up[1]*gyro[0])
            };
            const float weight=std::clamp(1-std::abs(magnitude-1)*4,0.0f,1.0f)*dt*3;
            for(unsigned axis=0;axis<3;++axis)
                up[axis]=rotated[axis]+weight*(accel[axis]/std::max(magnitude,0.05f)-rotated[axis]);
            const float norm=std::sqrt(up[0]*up[0]+up[1]*up[1]+up[2]*up[2]);
            for(auto& axis:up) axis/=norm;
        }
        haveSample=true;
        lastGood=now;
        const float vertical=accel[0]*up[0]+accel[1]*up[1]+accel[2]*up[2];
        const float yaw=gyro[0]*up[0]+gyro[1]*up[1]+gyro[2]*up[2];
        const float movement=std::sqrt(std::max(0.0f,magnitude*magnitude-2*vertical+1));
        const float upwardAcceleration=vertical-1;
        // Remove gravity from the board's rearward axis and flip it to face forward.
        const float forwardAcceleration=up[2]-accel[2];
        latest={up[0],yaw,gyro[2],std::max(0.0f,upwardAcceleration),movement,
                forwardAcceleration,upwardAcceleration};
        return latest;
    }
};
}
