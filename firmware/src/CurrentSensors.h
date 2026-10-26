#pragma once
#include <stdint.h>
void beginCurrentSensors();
float currentSensorsScale(uint32_t now);

// Battery discharge mA; charging contributes zero, 65535 means unavailable average.
struct CurrentTelemetry { uint16_t leftAverageMA, rightAverageMA, leftLimitMA, rightLimitMA; };
CurrentTelemetry currentSensorsTelemetry();
