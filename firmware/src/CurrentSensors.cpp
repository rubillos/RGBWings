#include "CurrentSensors.h"
#include <Arduino.h>
#include <Wire.h>
#include "hardware-defs.h"
#include "CurrentLimiter.h"
#include <Adafruit_INA237.h>
#include <cmath>

namespace {
CurrentLimiter currentLimiter;
bool sensorsReady=false;
uint32_t lastCurrentRead=0;
// The library's readCurrent() narrows an I2C failure to int16_t(-1),
// indistinguishable from real negative current. Use its checked BusIO overload.
class CurrentSensor : public Adafruit_INA237 {
public:
    float readCurrent() override {
        Adafruit_I2CRegister current(i2c_dev,INA2XX_REG_CURRENT,2,MSBFIRST);
        uint16_t raw;
        if(!current.read(&raw)) return NAN;
        return int16_t(raw)*_current_lsb*1000.0f;
    }
};
CurrentSensor leftSensor, rightSensor;

}
void beginCurrentSensors() {
    Wire.begin();
    Wire.setClock(400000); // Shared bus: all devices support 400 kHz Fast-mode.
    Wire.setTimeOut(5);
    sensorsReady=true;
    auto configure=[](CurrentSensor& sensor,uint8_t address) {
        bool ok=sensor.begin(address,&Wire);
        if(ok) {
            sensor.setADCRange(0); // +/-163.84 mV, matching the previous range.
            sensor.setShunt(0.015f,10.0f);
            sensor.setCurrentConversionTime(INA2XX_TIME_1052_us);
            sensor.setAveragingCount(INA2XX_COUNT_16);
            sensor.setMode(INA2XX_MODE_CONT_SHUNT);
            // Configuration setters don't return status; verify before limiting.
            ok=sensor.getADCRange()==0
                && sensor.getCurrentConversionTime()==INA2XX_TIME_1052_us
                && sensor.getAveragingCount()==INA2XX_COUNT_16
                && sensor.getMode()==INA2XX_MODE_CONT_SHUNT;
        }
        if(!ok) Serial.printf("INA237 unavailable at 0x%02X; current limit held\n",address);
        return ok;
    };
    bool leftReady=configure(leftSensor,i2c_current_sense_1);
    bool rightReady=configure(rightSensor,i2c_current_sense_2);
    sensorsReady=leftReady && rightReady;
}
float currentSensorsScale(uint32_t now) {
    if(uint32_t(now-lastCurrentRead)<20000) return currentLimiter.scale;
    float seconds=std::min(0.1f,uint32_t(now-lastCurrentRead)/1000000.0f);
    lastCurrentRead=now;
    if(!sensorsReady) return currentLimiter.scale;
    float left=leftSensor.readCurrent()/1000.0f;
    float right=rightSensor.readCurrent()/1000.0f;
    if(!std::isfinite(left) || !std::isfinite(right)) return currentLimiter.scale;
    // Preserve negative charging current; the limiter excludes it from discharge.
    return currentLimiter.update(left,right,seconds);
}

CurrentTelemetry currentSensorsTelemetry() {
    if(!currentLimiter.valid) return {65535,65535,3000,3000};
    auto milliamps=[](float amps) { return uint16_t(std::min(65534.0f,std::round(amps*1000))); };
    return {milliamps(currentLimiter.leftAverage),milliamps(currentLimiter.rightAverage),
            milliamps(currentLimiter.leftLimit.limit),milliamps(currentLimiter.rightLimit.limit)};
}
