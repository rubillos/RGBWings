#pragma once
#include <stdint.h>
void beginCurrentSensors();
float currentSensorsScale(uint32_t now);

// Signed milliamps, negative while charging. INT16_MIN means unavailable.
struct BatteryCurrents { int16_t leftMA, rightMA; };
BatteryCurrents batteryCurrents();

// Battery discharge mA; charging contributes zero, 65535 means unavailable average.
struct CurrentTelemetry { uint16_t leftAverageMA, rightAverageMA, leftLimitMA, rightLimitMA; };
CurrentTelemetry currentSensorsTelemetry();

#ifdef WINGS_HARDWARE_VALIDATION
void logI2CScan();
void logCurrentSensorReadings();
#endif
