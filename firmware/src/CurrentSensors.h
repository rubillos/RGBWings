#pragma once
#include <stdint.h>
void beginCurrentSensors();
float currentSensorsScale(uint32_t now);

// Signed milliamps, negative while charging. INT16_MIN means unavailable.
struct BatteryCurrents { int16_t leftMA, rightMA; };
BatteryCurrents batteryCurrents();

// Estimated minutes until the first pack is depleted. UINT16_MAX means unavailable.
uint16_t batteryRuntimeMinutes(uint8_t leftPercent, uint8_t rightPercent);

// Battery discharge mA; charging contributes zero, 65535 means unavailable average.
struct CurrentTelemetry { uint16_t leftAverageMA, rightAverageMA, leftLimitMA, rightLimitMA; };
CurrentTelemetry currentSensorsTelemetry();

#ifdef WINGS_HARDWARE_VALIDATION
void logI2CScan();
void logCurrentSensorReadings();
#endif
