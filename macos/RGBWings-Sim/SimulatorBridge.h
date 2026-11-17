#ifndef RGBWINGS_SIMULATOR_BRIDGE_H
#define RGBWINGS_SIMULATOR_BRIDGE_H
#include <stdint.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
unsigned simPatternCount(void);
uint16_t simPatternID(unsigned index);
const char *simPatternName(uint16_t identifier);
bool simPatternHasSpeed(uint16_t identifier);
bool simPatternMirrors(uint16_t identifier);
bool simPatternUsesMotion(uint16_t identifier);
void simSetMotion(float rightWingRise,float rightWingForwardRate);
void simSetAcceleration(float forward,float upward);
void simTriggerImpact(float strength);
unsigned simPixelCount(void);
float simTipPosition(void);
void simSelectPattern(uint16_t identifier);
void simSetBrightness(uint8_t brightness);
void simSetSpeed(uint16_t speed);
// Linear, gamma/brightness-corrected RGB including the dedicated white channel.
// Caller supplies pixelCount * 2 * 4 floats, left wing then right wing.
void simCoordinate(float position, float *horizontal, float *vertical);
void simRender(uint32_t microseconds, float *colors);
#ifdef __cplusplus
}
#endif

#endif // RGBWINGS_SIMULATOR_BRIDGE_H
