#include "WingsController.h"
#include "WingsBLE.h"
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <freertos/queue.h>
#ifdef WINGS_TEST_DEVICE
#include <Preferences.h>
#endif
#ifndef WINGS_TEST_DEVICE
#include "CurrentSensors.h"
#include "FuelGauges.h"
#endif

namespace Wings {
namespace {
State current;
Engine engine;
float brightnessScale = 1.0f;
portMUX_TYPE lock=portMUX_INITIALIZER_UNLOCKED;
NimBLECharacteristic *stateChar, *resultChar, *batteryChar;
struct Request { uint8_t data[8]; size_t size; uint16_t connection; };
StaticQueue_t queueStorage;
uint8_t queueBytes[sizeof(Request)];
QueueHandle_t requests;
void result(const Request& r,uint8_t status) {
    uint8_t data[]={5,r.data[1],r.data[2],status};
    resultChar->setValue(data,sizeof(data));
    resultChar->indicate(r.connection);
}
class Callbacks:public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* c,NimBLEConnInfo& connection) override {
        auto v=c->getValue();
        if(v.size()<3) return; // NimBLE's onWrite cannot return an ATT error.
        Request r{}; r.size=v.size(); r.connection=connection.getConnHandle();
        memcpy(r.data,v.data(),std::min<size_t>(v.size(),sizeof(r.data)));
        if(xQueueSend(requests,&r,0)!=pdTRUE) result(r,7);
    }
} callbacks;
}
#ifdef WINGS_TEST_DEVICE
namespace {
int pendingPatternSteps = 0;
bool animationPaused = false;
Preferences testPreferences;
bool testPreferencesReady = false;
uint16_t savedTestPattern = static_cast<uint16_t>(PatternID::Wobble);
}
void toggleTestAnimationPaused() { animationPaused = !animationPaused; }
bool testAnimationPaused() { return animationPaused; }
void stepTestPattern(int direction) {
    pendingPatternSteps += direction < 0 ? -1 : 1;
}
#endif
float outputBrightnessScale() { return brightnessScale; }
State snapshot() {
    portENTER_CRITICAL(&lock); auto copy=current; portEXIT_CRITICAL(&lock); return copy;
}
void configure(NimBLEService* service, uint8_t bootBrightness, uint16_t pixelCount) {
    // Set the initial state before publishing GATT values or advertising.
    current.brightness=bootBrightness;
    current.pixelCount=pixelCount;
#ifdef WINGS_TEST_DEVICE
    testPreferencesReady=testPreferences.begin("wings-test",false);
    if(testPreferencesReady) {
        savedTestPattern=testPreferences.getUShort("pattern",current.patternID);
        if(savedTestPattern<patternCount) current.patternID=savedTestPattern;
        else savedTestPattern=current.patternID;
    } else Serial.println("Test pattern storage unavailable");
#endif
    const uint8_t info[]={5,uint8_t(pixelCount),uint8_t(pixelCount>>8)};
    service->getCharacteristic(WingsBLE::deviceInfoUUID)->setValue(info,sizeof(info));
    requests=xQueueCreateStatic(1,sizeof(Request),queueBytes,&queueStorage);
    stateChar=service->getCharacteristic(WingsBLE::stateUUID);
    resultChar=service->getCharacteristic(WingsBLE::resultUUID);
    batteryChar=service->getCharacteristic(WingsBLE::batteriesUUID);
    auto bytes=current.bytes(); stateChar->setValue(bytes.data(),bytes.size());
    uint8_t initial[]={5,0,0,255}; resultChar->setValue(initial,sizeof(initial));
    uint8_t batteries[]={5,255,255}; batteryChar->setValue(batteries,sizeof(batteries));
    service->getCharacteristic(WingsBLE::patternCatalogUUID)->setValue(reinterpret_cast<const uint8_t*>(catalog()),catalogSize());
    service->getCharacteristic(WingsBLE::commandUUID)->setCallbacks(&callbacks);
}
void frame(RGBWCanvas& left,RGBWCanvas& right,uint32_t now) {
    State next=snapshot(); auto before=next.bytes();
    Request r{}; bool received=xQueueReceive(requests,&r,0)==pdTRUE;
    uint8_t status=received?next.apply(r.data,r.size):0;
#ifdef WINGS_TEST_DEVICE
    if (pendingPatternSteps != 0) {
        next.patternID = stepAlphabeticalPattern(next.patternID, pendingPatternSteps);
        next.adjusting = false;
        ++next.restart;
        pendingPatternSteps = 0;
    }
#endif
#ifdef WINGS_TEST_DEVICE
    // Hold the pixels and simulation phase, while continuing BLE processing.
    if (animationPaused) engine.lastMicros = now;
    else engine.render(next,left,right,now);
#else
    engine.render(next,left,right,now);
#endif
#ifndef WINGS_TEST_DEVICE
    brightnessScale = currentSensorsScale(now);
    if(brightnessScale<1.0f) {
        for(auto* canvas : {&left,&right}) {
            for(size_t i=0;i<canvas->count;++i) {
                auto pixel=canvas->pixels[i].corrected(canvas->gamma);
                for(auto& channel : pixel.col) channel=uint8_t(channel*brightnessScale);
                canvas->pixels[i]=pixel;
            }
        }
    }
#endif
    next.brightnessLimitPercent=brightnessScale<1.0f
        ? uint8_t(std::min(99.0f, next.brightness*100.0f/255.0f*brightnessScale)) : 100;
#ifndef WINGS_TEST_DEVICE
    static uint32_t lastTelemetry=0;
    if(uint32_t(now-lastTelemetry)>=1000000) {
        lastTelemetry=now;
        auto telemetry=currentSensorsTelemetry();
        next.leftAverageMA=telemetry.leftAverageMA;
        next.rightAverageMA=telemetry.rightAverageMA;
        next.currentLimitMA=telemetry.leftLimitMA;
        next.rightCurrentLimitMA=telemetry.rightLimitMA;
    }
#endif
    portENTER_CRITICAL(&lock); current=next; portEXIT_CRITICAL(&lock);
    auto after=next.bytes();
    if(after!=before) {stateChar->setValue(after.data(),after.size()); stateChar->notify();}
    if(received) result(r,status);
}
void poll() {
    static uint32_t last=0;
#ifdef WINGS_TEST_DEVICE
    // Persist selections from either touch controls or BLE, outside rendering.
    // Adjust retains the underlying normal pattern, so it is never restored.
    const auto selectedPattern=snapshot().patternID;
    if(testPreferencesReady && selectedPattern!=savedTestPattern) {
        if(testPreferences.putUShort("pattern",selectedPattern)==sizeof(selectedPattern))
            savedTestPattern=selectedPattern;
        else Serial.println("Could not save test pattern");
    }
#endif
#ifndef WINGS_TEST_DEVICE
    // Refresh reads immediately after sampling, independently of notification cadence.
    if(batteryChar) {
        auto levels=fuelGaugeLevels();
        uint8_t batteries[]={5,levels.left,levels.right};
        static BatteryLevels previous;
        if(previous.left!=levels.left || previous.right!=levels.right) {
            batteryChar->setValue(batteries,sizeof(batteries));
            previous=levels;
        }
    }
#endif
    if(batteryChar && uint32_t(millis()-last)>=10000) {
        last=millis();
        batteryChar->notify();
    }
}
}
