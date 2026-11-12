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
constexpr uint8_t bootLEDIntensity=32;
constexpr uint8_t statusFlashIntensity=128;
constexpr uint32_t bootFlashHalfPeriodMs=35;
constexpr uint32_t statusFlashMs=100;

void updateStatusLED(bool cycleStarted=false) {
    enum class Flash { None, Command, Cycle };
    static Flash flash=Flash::None;
    static uint32_t flashStartedMs=0;
    const uint32_t now=millis();
    Flash next=flash;
    if(uint32_t(now-flashStartedMs)>=statusFlashMs) next=Flash::None;
    if(Wings::takeCommandActivity()) {
        next=Flash::Command;
        flashStartedMs=now;
    } else if(next!=Flash::Command && cycleStarted) {
        next=Flash::Cycle;
        flashStartedMs=now;
    }
    if(next==flash) return;
    flash=next;
    if(flash==Flash::Command) rgbLedWrite(PIN_NEOPIXEL, statusFlashIntensity, 40, 0);
    else if(flash==Flash::Cycle) rgbLedWrite(PIN_NEOPIXEL, 0, statusFlashIntensity, statusFlashIntensity);
    else if(ledsReady && bleReady) rgbLedWrite(PIN_NEOPIXEL, 0, bootLEDIntensity, 0);
    else rgbLedWrite(PIN_NEOPIXEL, 0, 0, bootLEDIntensity);
    rmtDeinit(PIN_NEOPIXEL);
}

void logStatus() {
#ifdef WINGS_HARDWARE_VALIDATION
    // Native USB can enumerate after setup. Replay the boot scan on monitor attach.
    static bool monitorAttached=false;
    bool attached=bool(Serial);
    if(attached && !monitorAttached) {
        Serial.printf("Hardware validation: %u pixels per wing, LED GPIOs L=%u R=%u; LED=%s BLE=%s\n",
                      unsigned(num_leds_per_strip),unsigned(pin_strip_1),unsigned(pin_strip_2),
                      ledsReady ? "ready" : "failed",bleReady ? "ready" : "failed");
        logI2CScan();
    }
    monitorAttached=attached;
#endif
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
    char leftVoltage[16], rightVoltage[16];
    auto formatVoltage=[](char* output,size_t size,uint16_t value) {
        if(value==UINT16_MAX) snprintf(output,size,"n/a");
        else snprintf(output,size,"%umV",unsigned(value));
    };
    formatVoltage(leftVoltage,sizeof(leftVoltage),batteries.leftMillivolts);
    formatVoltage(rightVoltage,sizeof(rightVoltage),batteries.rightMillivolts);
    const auto state=Wings::snapshot();
    Serial.printf("LED updates=%lu/%lums draw=%luus transmit=%luus pattern=%s brightness=%u/255 "
                  "battery L=%s (%s) R=%s (%s) avg300s L=%s R=%s ceiling L=%umA R=%umA scale=%.1f%%\n",
                  (unsigned long)completedUpdates,(unsigned long)elapsedMs,
                  (unsigned long)lastDrawUs,(unsigned long)lastTransmitUs,
                  state.adjusting ? "Adjust" : Wings::pattern(state.patternID).name,unsigned(state.brightness),
                  leftBattery,leftVoltage,rightBattery,rightVoltage,leftAverage,rightAverage,
                  unsigned(current.leftLimitMA),unsigned(current.rightLimitMA),
                  double(Wings::outputBrightnessScale()*100.0f));
    completedUpdates=0;
#ifdef WINGS_HARDWARE_VALIDATION
    logCurrentSensorReadings();
    logMotionLightReadings();
#endif
}
}
void setup() {
    Serial.begin(115200);
    pinMode(NEOPIXEL_POWER, OUTPUT);
    digitalWrite(NEOPIXEL_POWER, NEOPIXEL_POWER_ON);
    delay(1); // Let the onboard NeoPixel power up before sending data.
    for(unsigned flash=0; flash<10; ++flash) {
        rgbLedWrite(PIN_NEOPIXEL, bootLEDIntensity, 0, 0);
        delay(bootFlashHalfPeriodMs);
        rgbLedWrite(PIN_NEOPIXEL, 0, 0, 0);
        delay(bootFlashHalfPeriodMs);
    }
    rgbLedWrite(PIN_NEOPIXEL, 0, 0, bootLEDIntensity);
    const uint32_t blueStartedMs=millis();
    // The pixel holds blue after releasing the RMT channel for wing setup.
    rmtDeinit(PIN_NEOPIXEL);
    beginCurrentSensors();
    beginFuelGauges();
    beginMotionLightSensors();
    bleReady=WingsBLE::begin(64, num_leds_per_strip);
    auto error=strips.begin(pin_strip_1,pin_strip_2,num_leds_per_strip);
    ledsReady=error==ESP_OK;
    if(!ledsReady) Serial.printf("LED initialization failed: %s\n",esp_err_to_name(error));
    if(!bleReady) Serial.println("BLE initialization failed");
#ifdef WINGS_HARDWARE_VALIDATION
    if(ledsReady) {
        error=strips.show(leftWing,nullptr); // Clear both strips even if BLE setup failed.
        ledsReady=error==ESP_OK;
        if(!ledsReady) Serial.printf("LED startup clear failed: %s\n",esp_err_to_name(error));
    }
    if(bleReady) Serial.println("BLE advertising as RGBWings; startup pattern is Off");
#endif
    if(ledsReady && bleReady) {
        constexpr uint32_t minimumBlueMs=150;
        const uint32_t blueElapsedMs=millis()-blueStartedMs;
        if(blueElapsedMs<minimumBlueMs) delay(minimumBlueMs-blueElapsedMs);
        rgbLedWrite(PIN_NEOPIXEL, 0, bootLEDIntensity, 0);
        rmtDeinit(PIN_NEOPIXEL);
    }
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
    updateStatusLED();
    logStatus();
    static uint32_t lastFrame=0;
    uint32_t now=micros();
    if(uint32_t(now-lastFrame)<16667 || (ledsReady && strips.busy())) return;
    lastFrame=now; // Skip missed frames; never block or accumulate a backlog.
    if(!bleReady) return;
    uint32_t drawStartedUs=micros();
    const bool cycleStarted=Wings::frame(leftWing,rightWing,now);
    lastDrawUs=uint32_t(micros()-drawStartedUs);
    if(cycleStarted) updateStatusLED(true);
    if(ledsReady) {
        auto state=Wings::snapshot();
        bool mirrored=state.adjusting || Wings::pattern(state.patternID).mirrors;
        transmitStartedUs=micros();
        auto error=strips.show(leftWing,mirrored?nullptr:&rightWing);
        transmitPending=error==ESP_OK;
        if(error!=ESP_OK) {ledsReady=false; Serial.printf("LED output failed: %s\n",esp_err_to_name(error));}
    }
}
