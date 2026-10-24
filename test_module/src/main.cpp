#include <Arduino.h>
#include <NimBLEDevice.h>
#include <TFT_eSPI.h>
#include "WingsBLE.h"
#include "WingsController.h"
#include <algorithm>

namespace {
TFT_eSPI display;
bool bleReady = false;
int lastStatus = -1;
std::array<uint8_t, 18> lastState{};

int connectionStatus() {
    if (!bleReady) return 0;
    auto* server = NimBLEDevice::getServer();
    if (server && server->getConnectedCount() > 0) return 2;
    return NimBLEDevice::getAdvertising()->isAdvertising() ? 1 : 3;
}

void showStatus(int status) {
    const char* labels[] = {"BLE failed - reset to retry", "Advertising - ready to connect",
                            "Connected", "Disconnected - not advertising"};
    const uint16_t colors[] = {TFT_RED, TFT_CYAN, TFT_GREEN, TFT_ORANGE};
    display.fillRect(0, 42, 320, 24, TFT_BLACK);
    display.setTextColor(colors[status], TFT_BLACK);
    display.drawString(labels[status], 12, 44, 2);
    Serial.printf("BLE: %s\n", labels[status]);
    lastStatus = status;
}

RGBWPixel leftPixels[144],rightPixels[144];
RGBWCanvas leftWing(leftPixels,144),rightWing(rightPixels,144);
void showState(const Wings::State& state) {
    display.fillRect(0,70,320,110,TFT_BLACK);
    display.setTextColor(TFT_WHITE,TFT_BLACK);
    const auto& pattern=Wings::pattern(state.patternID);
    display.drawString(state.adjusting ? "Adjust" : pattern.name,12,78,4);
    char text[64];
    snprintf(text,sizeof(text),"Brightness: %u%% (%u/255)",
             unsigned((state.brightness*100+127)/255),state.brightness);
    display.drawString(text,12,114,2);
    if(state.adjusting) snprintf(text,sizeof(text),"Pixel: %u / %u",state.pixelIndex,state.pixelCount-1);
    else if(pattern.hasSpeed) snprintf(text,sizeof(text),"Speed: %u%%",state.speed);
    else snprintf(text,sizeof(text),"Static pattern");
    display.drawString(text,12,142,2);
    lastState=state.bytes();
}
void showStrip(const RGBWCanvas& canvas,int y) {
    uint16_t image[288*8];
    for(size_t i=0;i<144;++i) {
        auto p=canvas.pixels[i].corrected(canvas.gamma);
        // A TFT has no W channel; add white to RGB, clamping each channel.
        uint16_t color=display.color565(std::min(255,int(p.r)+p.w),
            std::min(255,int(p.g)+p.w),std::min(255,int(p.b)+p.w));
        for(int row=0;row<8;++row) image[row*288+2*i]=image[row*288+2*i+1]=color;
    }
    display.pushImage(16,y,288,8,image);
}

}

void setup() {
    Serial.begin(115200);
    bleReady = WingsBLE::begin();
    display.init();
    display.setRotation(1);
    display.fillScreen(TFT_BLACK);
    display.setTextColor(TFT_WHITE, TFT_BLACK);
    display.drawString(WingsBLE::deviceName, 12, 10, 4);
    showStatus(connectionStatus());
    showState(Wings::snapshot());
    display.setSwapBytes(true);
    display.drawString("Left",16,181,1);
    display.drawString("Right",16,211,1);
}

void loop() {
    if(!bleReady) return;
    Wings::poll();
    static uint32_t lastFrame=0;
    uint32_t now=micros();
    if(uint32_t(now-lastFrame)<16667) return;
    lastFrame=now;
    Wings::frame(leftWing,rightWing,now);
    int status=connectionStatus();
    if(status!=lastStatus) showStatus(status);
    auto state=Wings::snapshot();
    if(state.bytes()!=lastState) showState(state);
    showStrip(leftWing,196);
    showStrip(rightWing,226);
}
