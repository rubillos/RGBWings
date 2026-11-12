#include "WingsBLE.h"
#include "WingsController.h"

#include <NimBLEDevice.h>

namespace WingsBLE {

bool begin(uint8_t bootBrightness, uint16_t pixelCount) {
    if (!NimBLEDevice::init(deviceName)) return false;

    NimBLEServer* server = NimBLEDevice::createServer();
    if (server == nullptr) return false;
    // Allow repeated discovery tests after the central disconnects.
    server->advertiseOnDisconnect(true);
    NimBLEService* service = server->createService(serviceUUID);
    if (service == nullptr) return false;

    // GATT surface shared by the physical controller and display test device.
    auto* command = service->createCharacteristic(commandUUID, NIMBLE_PROPERTY::WRITE);
    auto* result = service->createCharacteristic(
        resultUUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::INDICATE);
    auto* state = service->createCharacteristic(
        stateUUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    auto* batteries = service->createCharacteristic(
        batteriesUUID, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
    auto* catalog = service->createCharacteristic(patternCatalogUUID, NIMBLE_PROPERTY::READ);
    auto* info = service->createCharacteristic(deviceInfoUUID, NIMBLE_PROPERTY::READ);
    auto* motionCatalog = service->createCharacteristic(motionCatalogUUID, NIMBLE_PROPERTY::READ);
    if (!motionCatalog || !info || !command || !result || !state || !batteries || !catalog) return false;

    Wings::configure(service, bootBrightness, pixelCount);
    // NimBLE supplies the CCCDs for the indicate/notify characteristics.
    if (!server->start()) return false;

    NimBLEAdvertising* advertising = NimBLEDevice::getAdvertising();
    // Keep the 128-bit service UUID in the advertisement and the full name
    // in the scan response so both fit within legacy BLE's 31-byte limit.
    advertising->enableScanResponse(true);
    if (!advertising->addServiceUUID(serviceUUID)) return false;
    if (!advertising->setName(deviceName)) return false;
    return advertising->start(); // Indefinite, connectable advertising.
}

} // namespace WingsBLE
