#include "MotionLightSensors.h"
#include <Arduino.h>
#include "hardware-defs.h"
#include <Adafruit_LSM6DSOX.h>
#include <Adafruit_MAX44009.h>

namespace {
Adafruit_LSM6DSOX motion;
Adafruit_MAX44009 light;
}

void beginMotionLightSensors() {
    bool motionReady=motion.begin_I2C(i2c_accelerometer,&Wire);
    if(motionReady) {
        motion.setAccelRange(LSM6DS_ACCEL_RANGE_2_G);
        motion.setGyroRange(LSM6DS_GYRO_RANGE_250_DPS);
        motion.setAccelDataRate(LSM6DS_RATE_104_HZ);
        motion.setGyroDataRate(LSM6DS_RATE_104_HZ);
    }
    Serial.printf("LSM6DSOX at 0x%02X: %s\n",i2c_accelerometer,
                  motionReady ? "initialized" : "initialization failed");
    bool lightReady=light.begin(i2c_light_sensor,&Wire);
    if(lightReady) {
        light.enableInterrupt(false);
        light.setMode(MAX44009_MODE_DEFAULT);
    }
    Serial.printf("MAX44009 at 0x%02X: %s\n",i2c_light_sensor,
                  lightReady ? "initialized" : "initialization failed");
}
