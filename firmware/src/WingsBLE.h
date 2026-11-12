#pragma once
#include "WingStripConfig.h"
#include <cstdint>

namespace WingsBLE {

inline constexpr char deviceName[] = "RGBWings";
inline constexpr char serviceUUID[] = "9c7a0000-6e89-4b4a-a2c4-3f9049e62410";
inline constexpr char commandUUID[] = "9c7a0001-6e89-4b4a-a2c4-3f9049e62410";
inline constexpr char resultUUID[] = "9c7a0002-6e89-4b4a-a2c4-3f9049e62410";
inline constexpr char stateUUID[] = "9c7a0003-6e89-4b4a-a2c4-3f9049e62410";
inline constexpr char batteriesUUID[] = "9c7a0004-6e89-4b4a-a2c4-3f9049e62410";
inline constexpr char patternCatalogUUID[] = "9c7a0005-6e89-4b4a-a2c4-3f9049e62410";

inline constexpr char deviceInfoUUID[] = "9c7a0006-6e89-4b4a-a2c4-3f9049e62410";

inline constexpr char motionCatalogUUID[] = "9c7a0007-6e89-4b4a-a2c4-3f9049e62410";

// Call once during setup. BLE runs independently of the animation loop.
bool begin(uint8_t bootBrightness = 64, uint16_t pixelCount = num_leds_per_strip);

} // namespace WingsBLE
