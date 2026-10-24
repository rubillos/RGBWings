#pragma once
#include "WingsState.h"
class NimBLEService;
namespace Wings {
void configure(NimBLEService* service);
State snapshot();
// Called on a frame boundary from the rendering task, never the BLE callback.
void frame(RGBWCanvas& left, RGBWCanvas& right, uint32_t now);
void poll();
}
