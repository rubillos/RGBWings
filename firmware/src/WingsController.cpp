#include "WingsController.h"
#include "WingsBLE.h"
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <freertos/queue.h>
#include <Preferences.h>
#ifndef WINGS_HARDWARE_VALIDATION
#include <esp_system.h>
#endif
#include "MotionLightSensors.h"
#ifndef WINGS_TEST_DEVICE
#include <atomic>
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
void publishBatteries(uint8_t leftPercent, uint8_t rightPercent,
                      int16_t leftCurrentMA, int16_t rightCurrentMA,
                      uint16_t leftMillivolts, uint16_t rightMillivolts,
                      uint16_t runtimeMinutes) {
    const auto leftCurrent = uint16_t(leftCurrentMA), rightCurrent = uint16_t(rightCurrentMA);
    const uint8_t payload[] = {
        5, leftPercent, rightPercent,
        uint8_t(leftCurrent), uint8_t(leftCurrent >> 8),
        uint8_t(rightCurrent), uint8_t(rightCurrent >> 8),
        uint8_t(leftMillivolts), uint8_t(leftMillivolts >> 8),
        uint8_t(rightMillivolts), uint8_t(rightMillivolts >> 8),
        uint8_t(runtimeMinutes), uint8_t(runtimeMinutes >> 8)
    };
    batteryChar->setValue(payload, sizeof(payload));
}
struct Request { uint8_t data[61]; size_t size; uint16_t connection; };
StaticQueue_t queueStorage;
uint8_t queueBytes[sizeof(Request)];
QueueHandle_t requests;
Preferences patternPreferences;
bool patternStorageReady=false;
decltype(State::colorOverrides) savedColors{};
uint32_t colorSaveAttempt=0;
bool colorSaveFailed=false;

void saveColors(const State& state,uint32_t now) {
    if(!patternStorageReady || state.colorOverrides==savedColors) return;
    if(colorSaveFailed && uint32_t(now-colorSaveAttempt)<1000) return;
    colorSaveAttempt=now;
    colorSaveFailed=false;
    for(uint16_t id=0;id<patternIDLimit;++id) {
        const auto value=state.colorOverrides[id];
        if(value==savedColors[id]) continue;
        char key[12];
        snprintf(key,sizeof(key),"color-%u",unsigned(id));
        if(patternPreferences.putUShort(key,value)==sizeof(value)) savedColors[id]=value;
        else {
            colorSaveFailed=true;
            Serial.printf("Could not save color for pattern %u\n",unsigned(id));
        }
    }
}

#ifndef WINGS_HARDWARE_VALIDATION
uint16_t savedPattern;
bool patternSaveFailed=false;
uint32_t patternSaveFailedAt=0;

bool resetWasCrash() {
    switch(esp_reset_reason()) {
    case ESP_RST_PANIC:
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:
    case ESP_RST_CPU_LOCKUP:
        return true;
    default:
        return false;
    }
}

void savePattern(uint16_t selectedPattern,uint32_t now) {
    if(!patternStorageReady || selectedPattern==savedPattern) return;
    if(patternSaveFailed && uint32_t(now-patternSaveFailedAt)<1000) return;
    patternSaveFailed=patternPreferences.putUShort("pattern",selectedPattern)!=sizeof(selectedPattern);
    if(patternSaveFailed) {
        patternSaveFailedAt=now;
        Serial.println("Could not save selected pattern");
    } else savedPattern=selectedPattern;
}
#endif
#ifndef WINGS_TEST_DEVICE
std::atomic<bool> commandActivity{false};
#endif
void result(const Request& r,uint8_t status) {
    uint8_t data[]={5,r.data[1],r.data[2],status};
    resultChar->setValue(data,sizeof(data));
    resultChar->indicate(r.connection);
}
class Callbacks:public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* c,NimBLEConnInfo& connection) override {
        auto v=c->getValue();
        if(v.size()<3) return; // NimBLE's onWrite cannot return an ATT error.
#ifndef WINGS_TEST_DEVICE
        commandActivity.store(true, std::memory_order_relaxed);
#endif
        Request r{}; r.size=v.size(); r.connection=connection.getConnHandle();
        memcpy(r.data,v.data(),std::min<size_t>(v.size(),sizeof(r.data)));
        if(xQueueSend(requests,&r,0)!=pdTRUE) result(r,7);
    }
} callbacks;
}
#ifndef WINGS_TEST_DEVICE
bool takeCommandActivity() {
    return commandActivity.exchange(false, std::memory_order_relaxed);
}
#endif
#ifdef WINGS_TEST_DEVICE
namespace {
int pendingPatternSteps = 0;
bool animationPaused = false;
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
    constexpr const char* patternNamespace="wings-test";
#else
    constexpr const char* patternNamespace="wings";
#endif
    patternStorageReady=patternPreferences.begin(patternNamespace,false);
    if(patternStorageReady) {
#ifndef WINGS_HARDWARE_VALIDATION
        savedPattern=patternPreferences.getUShort("pattern",current.patternID);
        current.patternID=restoredPatternID(savedPattern);
#endif
        for(uint16_t id=0;id<patternIDLimit;++id) {
            if(pattern(id).defaultColor==noPatternColor) continue;
            char key[12];
            snprintf(key,sizeof(key),"color-%u",unsigned(id));
            const auto value=patternPreferences.getUShort(key,0);
            if(value && validPatternColor(value-1)) current.colorOverrides[id]=value;
        }
        savedColors=current.colorOverrides;
    } else Serial.println("Pattern storage unavailable");
#ifdef WINGS_HARDWARE_VALIDATION
    current.patternID=static_cast<uint16_t>(PatternID::Off);
#else
    if(resetWasCrash()) {
        current.patternID=static_cast<uint16_t>(PatternID::Off);
        Serial.println("Crash reset detected; starting in Off");
        savePattern(current.patternID,millis());
    }
#endif
    current.bootPatternID=current.patternID;
    const uint8_t info[]={5,uint8_t(pixelCount),uint8_t(pixelCount>>8)};
    service->getCharacteristic(WingsBLE::deviceInfoUUID)->setValue(info,sizeof(info));
    requests=xQueueCreateStatic(1,sizeof(Request),queueBytes,&queueStorage);
    stateChar=service->getCharacteristic(WingsBLE::stateUUID);
    resultChar=service->getCharacteristic(WingsBLE::resultUUID);
    batteryChar=service->getCharacteristic(WingsBLE::batteriesUUID);
    auto bytes=current.bytes(); stateChar->setValue(bytes.data(),bytes.size());
    uint8_t initial[]={5,0,0,255}; resultChar->setValue(initial,sizeof(initial));
    publishBatteries(UINT8_MAX, UINT8_MAX, INT16_MIN, INT16_MIN, UINT16_MAX, UINT16_MAX, UINT16_MAX);
    service->getCharacteristic(WingsBLE::patternCatalogUUID)->setValue(reinterpret_cast<const uint8_t*>(catalog()),catalogSize());
    service->getCharacteristic(WingsBLE::motionCatalogUUID)->setValue(reinterpret_cast<const uint8_t*>(catalog(true)),catalogSize(true));
    service->getCharacteristic(WingsBLE::commandUUID)->setCallbacks(&callbacks);
}
bool frame(RGBWCanvas& left,RGBWCanvas& right,uint32_t now) {
    State next=snapshot(); auto before=next.bytes();
    Request r{}; bool received=xQueueReceive(requests,&r,0)==pdTRUE;
    const auto restartBeforeCommand=next.restart;
    const bool wasCycling=next.cycling;
    uint8_t status=received?next.apply(r.data,r.size):0;
    if(received && status==0 && r.data[2]==7) {
#ifdef WINGS_TEST_DEVICE
        status=5;
#else
        if(!quickStartFuelGauges()) status=8;
#endif
    }
    if(received && status==0) next.noteCycleChange(r.data[2],now,wasCycling);
    const bool patternSelected=next.restart!=restartBeforeCommand;
#ifdef WINGS_TEST_DEVICE
    if (pendingPatternSteps != 0) {
        next.patternID = stepAlphabeticalPattern(next.patternID, pendingPatternSteps);
        next.bootPatternID = next.patternID;
        next.cycling = false;
        next.adjusting = false;
        ++next.restart;
        pendingPatternSteps = 0;
    }
#endif
    next.advanceCycle(now);
    bool cycleStarted=false;
#ifdef WINGS_TEST_DEVICE
    // Hold the pixels and simulation phase, while continuing BLE processing.
    if (animationPaused) engine.lastMicros = now;
    else {
        const auto motion=!next.adjusting && isMotionPattern(next.patternID) ? readWingMotion(now) : MotionInput{};
        cycleStarted=engine.render(next,left,right,now,patternSelected,motion);
    }
#else
    const auto motion=!next.adjusting && isMotionPattern(next.patternID) ? readWingMotion(now) : MotionInput{};
    cycleStarted=engine.render(next,left,right,now,patternSelected,motion);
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
    return cycleStarted;
}
void poll() {
    static uint32_t last=0;
    const uint32_t now=millis();
    const auto state=snapshot();
#ifndef WINGS_HARDWARE_VALIDATION
    savePattern(state.bootPatternID,now);
#endif
    saveColors(state,now);
    if(batteryChar && uint32_t(now-last)>=1000) {
        last=now;
#ifndef WINGS_TEST_DEVICE
        auto levels=fuelGaugeLevels();
        auto currents=batteryCurrents();
        publishBatteries(levels.left, levels.right, currents.leftMA, currents.rightMA,
                         levels.leftMillivolts, levels.rightMillivolts,
                         batteryRuntimeMinutes(levels.left, levels.right));
#endif
        batteryChar->notify();
    }
}
}
