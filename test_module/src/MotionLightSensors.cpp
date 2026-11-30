#include "MotionLightSensors.h"
#include "MotionSampler.h"
#include "hardware-defs.h"
#include <Adafruit_I2CDevice.h>

namespace {
bool motionReady=false;
uint8_t motionAddress=i2c_test_accelerometer;
constexpr uint8_t whoAmI=0x0F, expectedID=0x68;

bool readRegisters(uint8_t address,uint8_t reg,uint8_t* data,size_t count) {
    Adafruit_I2CDevice device(address,&Wire);
    return device.write_then_read(&reg,1,data,count);
}

uint8_t detectMotion() {
    for(uint8_t address : {i2c_test_accelerometer,uint8_t(0x6A)}) {
        uint8_t id=0;
        if(readRegisters(address,whoAmI,&id,1) && id==expectedID) return address;
    }
    return 0;
}

bool configureRegister(uint8_t reg,uint8_t value) {
    Adafruit_I2CDevice device(motionAddress,&Wire);
    const uint8_t bytes[]={reg,value};
    uint8_t actual=0;
    return device.write(bytes,sizeof(bytes)) &&
        readRegisters(motionAddress,reg,&actual,1) && actual==value;
}

bool readAxes(float (&accel)[3],float (&gyro)[3]) {
    uint8_t a[6],g[6];
    if(!readRegisters(motionAddress,0x28,a,sizeof(a)) ||
       !readRegisters(motionAddress,0x18,g,sizeof(g))) return false;
    for(unsigned axis=0;axis<3;++axis) {
        const auto offset=axis*2;
        accel[axis]=int16_t(uint16_t(a[offset]) | uint16_t(a[offset+1])<<8)*0.000122f;
        gyro[axis]=int16_t(uint16_t(g[offset]) | uint16_t(g[offset+1])<<8)*0.0001527163f;
    }
    return true;
}
}

void beginMotionLightSensors() {
    // Probe before touch starts; always restore the board's fixed bus wiring.
    Wire.begin(pin_test_sda,pin_test_scl,100000);
    Wire.setTimeOut(10);
    motionAddress=detectMotion();
    if(!motionAddress) {
        Wire.end();
        Wire.begin(pin_test_scl,pin_test_sda,100000);
        Wire.setTimeOut(10);
        const auto reversedAddress=detectMotion();
        Wire.end();
        Wire.begin(pin_test_sda,pin_test_scl,100000);
        Wire.setTimeOut(10);
        if(reversedAddress) {
            Serial.printf("LSM9DS1 at 0x%02X: SDA/SCL reversed; swap the two signal wires and reboot. Touch requires SDA=16 SCL=15. Motion disabled.\n",reversedAddress);
        } else {
            Serial.println("LSM9DS1 not found at 0x6A/0x6B in either wiring order; using neutral motion.");
        }
        return;
    }
    // Accel/gyro only: use BusIO for checked transfers. The full Adafruit
    // LSM9DS1 driver also requires a magnetometer at its default address.
    // ST LSM9DS1 datasheet, sections 7.12, 7.20, 7.23, 7.24, 7.26.
    motionReady=configureRegister(0x22,0x44) && // BDU, auto-increment, little endian
        configureRegister(0x1E,0x38) &&        // gyro XYZ enabled
        configureRegister(0x1F,0x38) &&        // accel XYZ enabled
        configureRegister(0x20,0x70) &&        // accel 119 Hz, +/-4 g
        configureRegister(0x10,0x60);          // gyro 119 Hz, +/-245 dps
    Serial.printf("LSM9DS1 at 0x%02X SDA=16 SCL=15: %s\n",motionAddress,
        motionReady ? "accel/gyro initialized (119 Hz); +X right, +Y up, +Z rearward" : "configuration failed; using neutral motion");
}

Wings::MotionInput readWingMotion(uint32_t now) {
    static Wings::MotionSampler sampler;
    return motionReady ? sampler.sample(now,readAxes) : Wings::MotionInput{};
}
