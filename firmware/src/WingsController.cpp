#include "WingsController.h"
#include "WingsBLE.h"
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <freertos/queue.h>

namespace Wings {
namespace {
State current;
Engine engine;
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
State snapshot() {
    portENTER_CRITICAL(&lock); auto copy=current; portEXIT_CRITICAL(&lock); return copy;
}
void configure(NimBLEService* service) {
    requests=xQueueCreateStatic(1,sizeof(Request),queueBytes,&queueStorage);
    stateChar=service->getCharacteristic(WingsBLE::stateUUID);
    resultChar=service->getCharacteristic(WingsBLE::resultUUID);
    batteryChar=service->getCharacteristic(WingsBLE::batteriesUUID);
    auto bytes=current.bytes(); stateChar->setValue(bytes.data(),bytes.size());
    uint8_t initial[]={5,0,0,255}; resultChar->setValue(initial,sizeof(initial));
    uint8_t batteries[]={5,255,255}; batteryChar->setValue(batteries,sizeof(batteries));
    service->getCharacteristic(WingsBLE::patternCatalogUUID)->setValue(catalog());
    service->getCharacteristic(WingsBLE::commandUUID)->setCallbacks(&callbacks);
}
void frame(RGBWCanvas& left,RGBWCanvas& right,uint32_t now) {
    State next=snapshot(); auto before=next.bytes();
    Request r{}; bool received=xQueueReceive(requests,&r,0)==pdTRUE;
    uint8_t status=received?next.apply(r.data,r.size):0;
    engine.render(next,left,right,now);
    portENTER_CRITICAL(&lock); current=next; portEXIT_CRITICAL(&lock);
    auto after=next.bytes();
    if(after!=before) {stateChar->setValue(after.data(),after.size()); stateChar->notify();}
    if(received) result(r,status);
}
void poll() {
    static uint32_t last=0;
    if(batteryChar && uint32_t(millis()-last)>=10000) {last=millis(); batteryChar->notify();}
}
}
