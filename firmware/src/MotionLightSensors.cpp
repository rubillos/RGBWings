#include "MotionLightSensors.h"
#include <Arduino.h>
#include "hardware-defs.h"
#include <Adafruit_LSM6DSOX.h>
#include <Adafruit_MAX44009.h>

namespace {
Adafruit_LSM6DSOX motion;
Adafruit_MAX44009 light;
#ifdef WINGS_HARDWARE_VALIDATION
bool motionReadyForLog=false, lightReadyForLog=false;
#endif
}

void beginMotionLightSensors() {
    bool motionReady=motion.begin_I2C(i2c_accelerometer,&sensorWire);
    if(motionReady) {
        motion.setAccelRange(LSM6DS_ACCEL_RANGE_2_G);
        motion.setGyroRange(LSM6DS_GYRO_RANGE_250_DPS);
        motion.setAccelDataRate(LSM6DS_RATE_104_HZ);
        motion.setGyroDataRate(LSM6DS_RATE_104_HZ);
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
    motionReadyForLog=motionReady;
    lightReadyForLog=lightReady;
#endif
}

#ifdef WINGS_HARDWARE_VALIDATION
void logMotionLightReadings() {
    if(motionReadyForLog) {
        sensors_event_t accel{}, gyro{}, temperature{};
        motion.getEvent(&accel,&gyro,&temperature);
        Serial.printf("Accel (%.2f, %.2f, %.2f) m/s^2; gyro (%.2f, %.2f, %.2f) rad/s\n",
                      double(accel.acceleration.x),double(accel.acceleration.y),double(accel.acceleration.z),
                      double(gyro.gyro.x),double(gyro.gyro.y),double(gyro.gyro.z));
    }
    if(lightReadyForLog) Serial.printf("Light %.2f lux (nan=unavailable or overrange)\n",double(light.readLux()));
}
#endif
