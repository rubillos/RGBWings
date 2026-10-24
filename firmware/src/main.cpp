#include <Arduino.h>
#include "hardware-defs.h"
#include "RGBW_RMT.h"
#include "WingsBLE.h"
#include "WingsController.h"

RGBWPixel leftPixels[num_leds_per_strip], rightPixels[num_leds_per_strip];
RGBWCanvas leftWing(leftPixels,num_leds_per_strip), rightWing(rightPixels,num_leds_per_strip);
RGBWRMT strips;
bool ledsReady=false, bleReady=false;
void setup() {
    Serial.begin(115200);
    bleReady=WingsBLE::begin();
    auto error=strips.begin(pin_strip1,pin_strip2,num_leds_per_strip);
    ledsReady=error==ESP_OK;
    if(!ledsReady) Serial.printf("LED initialization failed: %s\n",esp_err_to_name(error));
    if(!bleReady) Serial.println("BLE initialization failed");
}
void loop() {
    if(bleReady) Wings::poll();
    if(ledsReady) {
        auto error=strips.poll();
        if(error!=ESP_OK) {ledsReady=false; Serial.printf("LED output failed: %s\n",esp_err_to_name(error));}
    }
    static uint32_t lastFrame=0;
    uint32_t now=micros();
    if(uint32_t(now-lastFrame)<16667 || (ledsReady && strips.busy())) return;
    lastFrame=now; // Skip missed frames; never block or accumulate a backlog.
    if(!bleReady) return;
    Wings::frame(leftWing,rightWing,now);
    if(ledsReady) {
        auto state=Wings::snapshot();
        bool mirrored=state.adjusting || Wings::pattern(state.patternID).mirrors;
        auto error=strips.show(leftWing,mirrored?nullptr:&rightWing);
        if(error!=ESP_OK) {ledsReady=false; Serial.printf("LED output failed: %s\n",esp_err_to_name(error));}
    }
}
