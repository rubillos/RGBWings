#pragma once

// Call after the shared STEMMA QT bus has been initialized.
void beginMotionLightSensors();

#ifdef WINGS_HARDWARE_VALIDATION
void logMotionLightReadings();
#endif
