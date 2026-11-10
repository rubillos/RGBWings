#include "FuelGauges.h"
#include <Arduino.h>
#include "hardware-defs.h"
#include <Adafruit_MAX1704X.h>
#include <cmath>

namespace {
// Adafruit's begin() fixes the address at 0x36 and resets the gauge. Bind
// its protected BusIO interface instead, preserving SOC across ESP32 resets
// and supporting the second gauge behind the LTC4316 address translator.
class FuelGauge : public Adafruit_MAX17048 {
public:
    bool attach(uint8_t address) {
        if(!i2c_dev) {
            i2c_dev=new Adafruit_I2CDevice(address,&sensorWire);
            status_reg=new Adafruit_BusIO_Register(i2c_dev,MAX1704X_STATUS_REG);
        }
        return i2c_dev->begin() && isDeviceReady();
    }
    ~FuelGauge() { delete status_reg; delete i2c_dev; }
};
FuelGauge leftGauge, rightGauge;
BatteryLevels levels;
uint32_t lastReadMs=0;
uint8_t readPercent(FuelGauge& gauge) {
    float percent=gauge.cellPercent();
    // BusIO's unchecked read returns UINT32_MAX on I2C failure. In
    // cellPercent() that becomes a value beyond the 16-bit SOC range.
    if(!std::isfinite(percent) || percent<0 || percent>=256) return 255;
    return uint8_t(std::round(std::min(100.0f,percent)));
}
}
void beginFuelGauges() {
    lastReadMs=millis();
    bool leftReady=leftGauge.attach(i2c_fuel_gauge_1);
    bool rightReady=rightGauge.attach(i2c_fuel_gauge_2);
    Serial.printf("MAX17048 at 0x%02X: %s\n",i2c_fuel_gauge_1,leftReady ? "detected" : "unavailable; will retry");
    Serial.printf("MAX17048 at 0x%02X: %s\n",i2c_fuel_gauge_2,rightReady ? "detected" : "unavailable; will retry");
}
void pollFuelGauges(uint32_t nowMs) {
    if(uint32_t(nowMs-lastReadMs)<1000) return;
    lastReadMs=nowMs;
    levels.left=readPercent(leftGauge);
    levels.right=readPercent(rightGauge);
}
BatteryLevels fuelGaugeLevels() { return levels; }
