#include <Arduino.h>
#include "hardware-defs.h"
#include "RGBW_RMT.h"
#include "WingsBLE.h"
#include "WingsController.h"
#include "CurrentSensors.h"
#include "FuelGauges.h"
#include "MotionLightSensors.h"

RGBWPixel leftPixels[num_leds_per_strip], rightPixels[num_leds_per_strip];
RGBWCanvas leftWing(leftPixels,num_leds_per_strip), rightWing(rightPixels,num_leds_per_strip);
RGBWRMT strips;
bool ledsReady=false, bleReady=false;
namespace {
uint32_t completedUpdates=0, lastDrawUs=0, lastTransmitUs=0, transmitStartedUs=0;
bool transmitPending=false;

void logStatus() {
    static uint32_t lastLogMs=0;
    uint32_t now=millis();
    if(uint32_t(now-lastLogMs)<1000) return;
    uint32_t elapsedMs=uint32_t(now-lastLogMs);
    lastLogMs=now;
    auto current=currentSensorsTelemetry();
    char leftAverage[16], rightAverage[16];
    auto formatAverage=[](char* output, size_t size, uint16_t value) {
        if(value==UINT16_MAX) snprintf(output,size,"n/a");
        else snprintf(output,size,"%umA",unsigned(value));
    };
    formatAverage(leftAverage,sizeof(leftAverage),current.leftAverageMA);
    formatAverage(rightAverage,sizeof(rightAverage),current.rightAverageMA);
    auto batteries=fuelGaugeLevels();
    char leftBattery[8], rightBattery[8];
    auto formatBattery=[](char* output, size_t size, uint8_t value) {
        if(value==255) snprintf(output,size,"n/a");
        else snprintf(output,size,"%u%%",unsigned(value));
    };
    formatBattery(leftBattery,sizeof(leftBattery),batteries.left);
    formatBattery(rightBattery,sizeof(rightBattery),batteries.right);
    Serial.printf("LED updates=%lu/%lums draw=%luus transmit=%luus battery L=%s R=%s avg300s L=%s R=%s ceiling L=%umA R=%umA scale=%.1f%%\n",
                  (unsigned long)completedUpdates,(unsigned long)elapsedMs,
                  (unsigned long)lastDrawUs,(unsigned long)lastTransmitUs,
                  leftBattery,rightBattery,leftAverage,rightAverage,unsigned(current.leftLimitMA),unsigned(current.rightLimitMA),
                  double(Wings::outputBrightnessScale()*100.0f));
    completedUpdates=0;
}
}
void setup() {
    Serial.begin(115200);
    beginCurrentSensors();
    beginFuelGauges();
    beginMotionLightSensors();
    bleReady=WingsBLE::begin(64, num_leds_per_strip);
    auto error=strips.begin(pin_strip_1,pin_strip_2,num_leds_per_strip);
    ledsReady=error==ESP_OK;
    if(!ledsReady) Serial.printf("LED initialization failed: %s\n",esp_err_to_name(error));
    if(!bleReady) Serial.println("BLE initialization failed");
}
void loop() {
    pollFuelGauges(millis());
    if(bleReady) Wings::poll();
    if(ledsReady) {
        auto error=strips.poll();
        if(error!=ESP_OK) {ledsReady=false; Serial.printf("LED output failed: %s\n",esp_err_to_name(error));}
        if(error==ESP_OK && transmitPending && !strips.busy()) {
            lastTransmitUs=uint32_t(micros()-transmitStartedUs);
            ++completedUpdates;
            transmitPending=false;
        }
    }
    logStatus();
    static uint32_t lastFrame=0;
    uint32_t now=micros();
    if(uint32_t(now-lastFrame)<16667 || (ledsReady && strips.busy())) return;
    lastFrame=now; // Skip missed frames; never block or accumulate a backlog.
    if(!bleReady) return;
    uint32_t drawStartedUs=micros();
    Wings::frame(leftWing,rightWing,now);
    lastDrawUs=uint32_t(micros()-drawStartedUs);
    if(ledsReady) {
        auto state=Wings::snapshot();
        bool mirrored=state.adjusting || Wings::pattern(state.patternID).mirrors;
        transmitStartedUs=micros();
        auto error=strips.show(leftWing,mirrored?nullptr:&rightWing);
        transmitPending=error==ESP_OK;
        if(error!=ESP_OK) {ledsReady=false; Serial.printf("LED output failed: %s\n",esp_err_to_name(error));}
    }
}
