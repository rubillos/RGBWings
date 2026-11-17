#include "CurrentSensors.h"
#include <Arduino.h>
#include "hardware-defs.h"
#include "CurrentLimiter.h"
#include "BatteryRuntime.h"
#include <Adafruit_INA237.h>
#include <cmath>

namespace {
CurrentLimiter currentLimiter;
Wings::BatteryRuntime batteryRuntime;
bool currentReadStarted=false;
bool leftReady=false, rightReady=false;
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
float leftAmps=NAN, rightAmps=NAN;

#ifdef WINGS_HARDWARE_VALIDATION
constexpr uint8_t firstScanAddress=0x08, lastScanAddress=0x77;
bool respondingAddresses[lastScanAddress-firstScanAddress+1]{};
#endif

}
void beginCurrentSensors() {
    sensorWire.begin();
    sensorWire.setClock(400000); // Shared bus: all devices support 400 kHz Fast-mode.
    sensorWire.setTimeOut(5);
#ifdef WINGS_HARDWARE_VALIDATION
    for(uint8_t address=firstScanAddress; address<=lastScanAddress; ++address) {
        sensorWire.beginTransmission(address);
        respondingAddresses[address-firstScanAddress]=sensorWire.endTransmission()==0;
    }
#endif
    auto configure=[](CurrentSensor& sensor,uint8_t address) {
        bool ok=sensor.begin(address,&sensorWire);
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
    leftReady=configure(leftSensor,i2c_current_sense_1);
    rightReady=configure(rightSensor,i2c_current_sense_2);
}
float currentSensorsScale(uint32_t now) {
    if(uint32_t(now-lastCurrentRead)<20000) return currentLimiter.scale;
    const uint32_t elapsed=now-lastCurrentRead;
    float seconds=std::min(0.1f,elapsed/1000000.0f);
    lastCurrentRead=now;
    leftAmps=leftReady ? leftSensor.readCurrent()/1000.0f : NAN;
    rightAmps=rightReady ? rightSensor.readCurrent()/1000.0f : NAN;
    batteryRuntime.sample(leftAmps,rightAmps,currentReadStarted ? elapsed : 0);
    currentReadStarted=true;
    if(!std::isfinite(leftAmps) || !std::isfinite(rightAmps)) return currentLimiter.scale;
    // Preserve negative charging current; the limiter excludes it from discharge.
    return currentLimiter.update(leftAmps,rightAmps,seconds);
}

uint16_t batteryRuntimeMinutes(uint8_t leftPercent, uint8_t rightPercent) {
    return batteryRuntime.minutes(leftPercent,rightPercent);
}

BatteryCurrents batteryCurrents() {
    auto milliamps=[](float amps) -> int16_t {
        return std::isfinite(amps) ? int16_t(std::round(amps*1000)) : INT16_MIN;
    };
    return {milliamps(leftAmps),milliamps(rightAmps)};
}

#ifdef WINGS_HARDWARE_VALIDATION
void logI2CScan() {
    Serial.printf("Boot I2C scan on STEMMA QT SDA=%u SCL=%u; responding addresses:",unsigned(SDA1),unsigned(SCL1));
    for(uint8_t address=firstScanAddress; address<=lastScanAddress; ++address) {
        if(respondingAddresses[address-firstScanAddress]) Serial.printf(" 0x%02X",unsigned(address));
    }
    Serial.println();
}

void logCurrentSensorReadings() {
    Serial.printf("Battery current L=%.3fA R=%.3fA (nan=unavailable)\n",
                  double(leftAmps),double(rightAmps));
}
#endif

CurrentTelemetry currentSensorsTelemetry() {
    if(!currentLimiter.valid) return {65535,65535,3000,3000};
    auto milliamps=[](float amps) { return uint16_t(std::min(65534.0f,std::round(amps*1000))); };
    return {milliamps(currentLimiter.leftAverage),milliamps(currentLimiter.rightAverage),
            milliamps(currentLimiter.leftLimit.limit),milliamps(currentLimiter.rightLimit.limit)};
}
