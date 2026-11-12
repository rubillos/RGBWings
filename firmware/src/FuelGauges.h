#pragma once
#include <stdint.h>

struct BatteryLevels {
    uint8_t left=255, right=255;
    uint16_t leftMillivolts=UINT16_MAX, rightMillivolts=UINT16_MAX;
};
// Shared STEMMA QT bus must already be initialized. No gauge reset or quick-start.
void beginFuelGauges();
void pollFuelGauges(uint32_t nowMs);
BatteryLevels fuelGaugeLevels();
bool quickStartFuelGauges();
