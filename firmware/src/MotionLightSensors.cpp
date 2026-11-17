#include "MotionLightSensors.h"
#include <Arduino.h>
#include "hardware-defs.h"
#include <Adafruit_LSM6DSOX.h>
#include <Adafruit_MAX44009.h>
#include <algorithm>
#include <cmath>

namespace {
class MotionSensor : public Adafruit_LSM6DSOX {
public:
    bool enableBlockDataUpdate() {
        Adafruit_BusIO_Register control(i2c_dev,LSM6DS_CTRL3_C);
        Adafruit_BusIO_RegisterBits blockDataUpdate(&control,1,6);
        return blockDataUpdate.write(true);
    }
    bool readAxes(float (&accel)[3],float (&gyro)[3]) {
        // getEvent() in the Adafruit driver does not propagate I2C read failures.
        Adafruit_BusIO_Register axes(i2c_dev,LSM6DS_OUTX_L_G,12);
        uint8_t bytes[12];
        if(!axes.read(bytes,sizeof(bytes))) return false;
        auto raw=[&](unsigned offset) {
            return int16_t(uint16_t(bytes[offset]) | uint16_t(bytes[offset+1])<<8);
        };
        for(unsigned axis=0;axis<3;++axis) {
            gyro[axis]=raw(axis*2)*0.0001527163f; // 8.75 mdps/LSB at 250 dps
            accel[axis]=raw(6+axis*2)*0.000122f; // g/LSB at 4 g
        }
        return true;
    }
};
MotionSensor motion;
bool motionReady=false;

Adafruit_MAX44009 light;
#ifdef WINGS_HARDWARE_VALIDATION
bool lightReadyForLog=false;
#endif
}

void beginMotionLightSensors() {
    motionReady=motion.begin_I2C(i2c_accelerometer,&sensorWire);
    if(motionReady) {
        motion.setAccelRange(LSM6DS_ACCEL_RANGE_4_G);
        motion.setGyroRange(LSM6DS_GYRO_RANGE_250_DPS);
        motion.setAccelDataRate(LSM6DS_RATE_104_HZ);
        motion.setGyroDataRate(LSM6DS_RATE_104_HZ);
        motionReady=motion.enableBlockDataUpdate();
    }
    Serial.printf("LSM6DSOX at 0x%02X: %s\n",i2c_accelerometer,
                  motionReady ? "initialized" : "initialization failed");
    bool lightReady=light.begin(i2c_light_sensor,&sensorWire);
    if(lightReady) {
        light.enableInterrupt(false);
        light.setMode(MAX44009_MODE_DEFAULT);
    }
    Serial.printf("MAX44009 at 0x%02X: %s\n",i2c_light_sensor,
                  lightReady ? "initialized" : "initialization failed");
#ifdef WINGS_HARDWARE_VALIDATION
    lightReadyForLog=lightReady;
#endif
}

Wings::MotionInput readWingMotion(uint32_t now) {
    static uint32_t lastGood=0;
    static bool haveSample=false;
    static float up[3]{};
    static Wings::MotionInput latest;
    if(!motionReady) return {};
    const uint32_t elapsed=now-lastGood;
    if(haveSample && elapsed<10000) return latest;

    float accel[3], gyro[3];
    if(!motion.readAxes(accel,gyro)) return haveSample && elapsed<100000 ? latest : Wings::MotionInput{};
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

#ifdef WINGS_HARDWARE_VALIDATION
void logMotionLightReadings() {
    float accel[3], gyro[3];
    if(motionReady && motion.readAxes(accel,gyro)) {
        Serial.printf("Accel (%.2f, %.2f, %.2f) g; gyro (%.2f, %.2f, %.2f) rad/s\n",
                      double(accel[0]),double(accel[1]),double(accel[2]),
                      double(gyro[0]),double(gyro[1]),double(gyro[2]));
    }
    if(lightReadyForLog) Serial.printf("Light %.2f lux (nan=unavailable or overrange)\n",double(light.readLux()));
}
#endif
