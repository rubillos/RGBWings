#include "FuelGauges.h"
#include <Arduino.h>
#include "hardware-defs.h"
#include <Adafruit_MAX1704X.h>
#include <algorithm>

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
    void sample(uint8_t& percent,uint16_t& millivolts) {
        percent=255;
        millivolts=UINT16_MAX;
        if(!isDeviceReady()) return;
        Adafruit_BusIO_Register soc(i2c_dev,MAX1704X_SOC_REG,2,MSBFIRST);
        Adafruit_BusIO_Register voltage(i2c_dev,MAX1704X_VCELL_REG,2,MSBFIRST);
        uint16_t rawSoc, rawVoltage;
        const bool hasSoc=soc.read(&rawSoc);
        const bool hasVoltage=voltage.read(&rawVoltage);
        if(hasSoc) percent=uint8_t(std::min(100u,(unsigned(rawSoc)+128)/256));
        if(hasVoltage) millivolts=uint16_t((unsigned(rawVoltage)*5+32)/64);
        if(!hasSoc || !hasVoltage) return;

        // Compare before rounding to whole percent and millivolts for telemetry.
        const bool needsQuickStart=rawSoc<10u*256u && unsigned(rawVoltage)*5u>4000u*64u;
        if(!needsQuickStart) {
            autoQuickStartSent=false;
        } else if(!autoQuickStartSent && requestQuickStart()) {
            autoQuickStartSent=true;
            Serial.printf("MAX17048 at 0x%02X: automatic Quick-Start\n",i2c_dev->address());
        }
    }
    bool requestQuickStart() {
        if(!i2c_dev) return false;
        // MODE requires a 16-bit write. Quick-Start is bit 14.
        Adafruit_BusIO_Register mode(i2c_dev,MAX1704X_MODE_REG,2,MSBFIRST);
        return mode.write(0x4000);
    }
    ~FuelGauge() { delete status_reg; delete i2c_dev; }
private:
    bool autoQuickStartSent=false;
};
FuelGauge leftGauge, rightGauge;
BatteryLevels levels;
uint32_t lastReadMs=0;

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
    leftGauge.sample(levels.left,levels.leftMillivolts);
    rightGauge.sample(levels.right,levels.rightMillivolts);
}
BatteryLevels fuelGaugeLevels() { return levels; }
bool quickStartFuelGauges() {
    const bool leftStarted=leftGauge.requestQuickStart();
    const bool rightStarted=rightGauge.requestQuickStart();
    if(!leftStarted || !rightStarted) {
        Serial.printf("Battery Quick-Start: left %s, right %s\n",
                      leftStarted ? "sent" : "failed", rightStarted ? "sent" : "failed");
    }
    return leftStarted && rightStarted;
}
