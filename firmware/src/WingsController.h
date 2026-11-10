#pragma once
#include "WingsState.h"
class NimBLEService;
namespace Wings {
void configure(NimBLEService* service, uint8_t bootBrightness, uint16_t pixelCount);
State snapshot();
#ifndef WINGS_TEST_DEVICE
// Consumed by the physical controller's status LED.
bool takeCommandActivity();
#endif
// Rendering-task diagnostic; not part of the BLE state.
float outputBrightnessScale();
// Called on a frame boundary from the rendering task, never the BLE callback.
// Returns true when a cycle starts independently of a BLE pattern selection.
bool frame(RGBWCanvas& left, RGBWCanvas& right, uint32_t now);
void poll();
#ifdef WINGS_TEST_DEVICE
// Test display controls, applied by the rendering task at the next frame.
void stepTestPattern(int direction);
void toggleTestAnimationPaused();
bool testAnimationPaused();
#endif
}
