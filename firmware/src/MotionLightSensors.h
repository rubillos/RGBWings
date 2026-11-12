#pragma once
#include "Patterns.h"

// Call after the shared STEMMA QT bus has been initialized.
void beginMotionLightSensors();
Wings::MotionInput readWingMotion(uint32_t now);

#ifdef WINGS_HARDWARE_VALIDATION
void logMotionLightReadings();
#endif
