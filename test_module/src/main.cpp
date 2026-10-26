#include <Arduino.h>
#include <NimBLEDevice.h>
#include <TFT_eSPI.h>
#include <Wire.h>
#include <FT6336.h>
#include "WingsBLE.h"
#include "WingsController.h"
#include "hardware-defs.h"
#include <algorithm>
#include <vector>
#include <cstring>


namespace {
TFT_eSPI display;
// Temporary full-wing preview; retain the normal controls for easy restoration.
constexpr bool wingPreview = true;
bool wingOutlineVisible = false;
TFT_eSprite wingImage(&display);
TFT_eSprite wingOutline(&display);
// Fixed test-board wiring from the supplied FT6336 vendor example.
FT6336 touch(16, 15, 17, 18, 240, 320);
constexpr int buttonWidth = 57;
constexpr int buttonHeight = wingPreview ? 39 : 38;
constexpr int buttonTop = wingPreview ? 39 : 171;
constexpr int buttonPositions[] = {wingPreview ? 68 : 36, 131, wingPreview ? 194 : 226};

void showHeading() {
    constexpr int headingFont = 4;
    const int sourceWidth = display.textWidth(WingsBLE::deviceName, headingFont);
    const int sourceHeight = display.fontHeight(headingFont);
    TFT_eSprite heading(&display);
    if (!heading.createSprite(sourceWidth, sourceHeight)) return;
    heading.fillSprite(TFT_BLACK);
    int characterX = 0;
    for (size_t index = 0; WingsBLE::deviceName[index]; ++index) {
        const uint16_t color = index == 0 ? TFT_RED : index == 1 ? TFT_GREEN :
                               index == 2 ? TFT_BLUE : TFT_WHITE;
        heading.setTextColor(color, TFT_BLACK);
        const char character[] = {WingsBLE::deviceName[index], '\0'};
        characterX += heading.drawString(character, characterX, 0, headingFont);
    }
    // Bitmap fonts only support integer text sizes; scale the heading by 6/5.
    const int scaledWidth = (sourceWidth * 6 + 2) / 5;
    const int scaledHeight = (sourceHeight * 6 + 2) / 5;
    for (int row = 0; row < scaledHeight; ++row) {
        for (int column = 0; column < scaledWidth; ++column) {
            display.drawPixel((320 - scaledWidth) / 2 + column, 8 + row,
                heading.readPixel(column * 5 / 6, row * 5 / 6));
        }
    }
    heading.deleteSprite();
}

void showPatternButtons(int pressedButton = -1) {
    const char* labels[] = {"Prev", "", "Next"};
    for (int index = 0; index < 3; ++index) {
        const bool pressed = index == pressedButton;
        const uint16_t background = pressed ? TFT_CYAN : display.color565(96, 96, 96);
        const uint16_t foreground = pressed ? TFT_BLACK : TFT_WHITE;
        display.fillRoundRect(buttonPositions[index], buttonTop, buttonWidth, buttonHeight, 6, background);
        display.drawRoundRect(buttonPositions[index], buttonTop, buttonWidth, buttonHeight, 6, TFT_WHITE);
        if (index == 1) {
            constexpr int symbolWidth = 13, symbolHeight = 16;
            const int symbolLeft = buttonPositions[index] + (buttonWidth - symbolWidth) / 2;
            const int symbolTop = buttonTop + (buttonHeight - symbolHeight) / 2 + 2;
            if (Wings::testAnimationPaused()) {
                display.fillTriangle(symbolLeft, symbolTop, symbolLeft,
                    symbolTop + symbolHeight - 1, symbolLeft + symbolWidth - 1,
                    symbolTop + symbolHeight / 2, foreground);
            } else {
                display.fillRect(symbolLeft, symbolTop, 4, symbolHeight, foreground);
                display.fillRect(symbolLeft + symbolWidth - 4, symbolTop, 4, symbolHeight, foreground);
            }
            continue;
        }
        const int sourceWidth = display.textWidth(labels[index], 4);
        const int sourceHeight = display.fontHeight(4);
        TFT_eSprite label(&display);
        if (!label.createSprite(sourceWidth, sourceHeight)) continue;
        label.fillSprite(background);
        label.setTextColor(foreground, background);
        label.drawString(labels[index], 0, 0, 4);
        // Scale to 64% of the font: 20% smaller than the previous 80% labels.
        const int scaledWidth = (sourceWidth * 16 + 12) / 25;
        const int scaledHeight = (sourceHeight * 16 + 12) / 25;
        const int labelX = buttonPositions[index] + (buttonWidth - scaledWidth) / 2;
        const int labelY = buttonTop + (buttonHeight - scaledHeight) / 2 + 2;
        for (int row = 0; row < scaledHeight; ++row) {
            for (int column = 0; column < scaledWidth; ++column) {
                display.drawPixel(labelX + column, labelY + row,
                    label.readPixel(column * 25 / 16, row * 25 / 16));
            }
        }
        label.deleteSprite();
    }
}

void pollTouch() {
    static uint32_t lastPoll = 0;
    static bool wasTouched = false;
    static int highlightedButton = -1;
    const uint32_t now = millis();
    if (uint32_t(now - lastPoll) < 20) return;
    lastPoll = now;
    touch.read();
    int touchedButton = -1;
    if (touch.isTouched) {
        const auto& point = touch.points[0];
        if (point.y >= buttonTop - 20 && point.y < buttonTop + buttonHeight + 20) {
            for (int index = 0; index < 3; ++index) {
                const int hitLeft = buttonPositions[index] - (index == 0 ? 20 : 0);
                const int hitRight = buttonPositions[index] + buttonWidth + (index == 2 ? 20 : 0);
                if (point.x >= hitLeft && point.x < hitRight) touchedButton = index;
            }
        }
    }
    if (wingPreview && touch.isTouched && !wasTouched && touch.points[0].y >= 120)
        wingOutlineVisible = !wingOutlineVisible;
    const bool activated = touchedButton >= 0 && !wasTouched;
    if (activated) {
        if (touchedButton == 1) Wings::toggleTestAnimationPaused();
        else Wings::stepTestPattern(touchedButton == 0 ? -1 : 1);
    }
    if (touchedButton != highlightedButton || activated) {
        showPatternButtons(touchedButton);
        highlightedButton = touchedButton;
    }
    wasTouched = touch.isTouched;
}
bool bleReady = false;
int lastStatus = -1;
decltype(Wings::State{}.bytes()) lastState{};

int connectionStatus() {
    if (!bleReady) return 0;
    auto* server = NimBLEDevice::getServer();
    if (server && server->getConnectedCount() > 0) return 2;
    return NimBLEDevice::getAdvertising()->isAdvertising() ? 1 : 3;
}

void drawConnectionDot(int status) {
    const uint16_t colors[] = {TFT_RED, TFT_DARKGREY, TFT_GREEN, TFT_DARKGREY};
    display.fillCircle(wingPreview ? 310 : 304, wingPreview ? 10 : 20,
        wingPreview ? 4 : 6, colors[status]);
}

void showStatus(int status) {
    const char* labels[] = {"BLE failed - reset to retry", "Ready",
                            "Connected", "Disconnected - not advertising"};
    drawConnectionDot(status);
    Serial.printf("BLE: %s\n", labels[status]);
    lastStatus = status;
}

constexpr int stripHeight = 8;
constexpr int stripX = (320 - num_leds_per_strip) / 2;
static_assert(num_leds_per_strip <= 320, "LED visualizer must fit the display width");
RGBWPixel leftPixels[num_leds_per_strip],rightPixels[num_leds_per_strip];
RGBWCanvas leftWing(leftPixels,num_leds_per_strip),rightWing(rightPixels,num_leds_per_strip);
void showState(const Wings::State& state) {
    if (wingPreview) {
        const auto& pattern = Wings::pattern(state.patternID);
        const char* name = state.adjusting ? "Adjust" : pattern.name;
        static String previousName;
        if (previousName != name) {
            display.fillRect(0, 0, 320, 57, TFT_BLACK);
            display.setTextColor(TFT_WHITE, TFT_BLACK);
            const int font = display.textWidth(name, 4) <= 312 ? 4 : 2;
            display.drawString(name, (320 - display.textWidth(name, font)) / 2, 6, font);
            if (lastStatus >= 0) drawConnectionDot(lastStatus);
            showPatternButtons();
            previousName = name;
        }
        lastState = state.bytes();
        return;
    }
    display.fillRect(0, 50, 320, 36, TFT_BLACK);
    display.fillRect(0, 220, 320, 20, TFT_BLACK);
    display.setTextColor(TFT_WHITE, TFT_BLACK);
    const auto& pattern = Wings::pattern(state.patternID);
    const char* patternName = state.adjusting ? "Adjust" : pattern.name;
    const int patternFont = display.textWidth(patternName, 4) <= 304 ? 4 : 2;
    display.drawString(patternName, (320 - display.textWidth(patternName, patternFont)) / 2, 54, patternFont);
    char text[64];
    const unsigned percent = (state.brightness * 100 + 127) / 255;
    snprintf(text, sizeof(text), "Brightness: %u%%", percent);
    display.drawString(text, 12, 222, 2);
    if (state.adjusting) snprintf(text, sizeof(text), "Pixel: %u / %u", state.pixelIndex, state.pixelCount - 1);
    else if (pattern.hasSpeed) snprintf(text, sizeof(text), "Speed: %u%%", state.speed);
    else snprintf(text, sizeof(text), "Static pattern");
    display.drawString(text, 308 - display.textWidth(text, 2), 222, 2);
    lastState=state.bytes();
}
void showStrip(const RGBWCanvas& canvas,int y) {
    uint16_t image[num_leds_per_strip*stripHeight];
    for(size_t i=0;i<canvas.count;++i) {
        auto p=canvas.pixels[i].corrected(canvas.gamma);
        // A TFT has no W channel; add white to RGB, clamping each channel.
        uint16_t color=display.color565(std::min(255,int(p.r)+p.w),
            std::min(255,int(p.g)+p.w),std::min(255,int(p.b)+p.w));
        for(int row=0;row<stripHeight;++row) image[row*num_leds_per_strip+i]=color;
    }
    display.pushImage(stripX,y,num_leds_per_strip,stripHeight,image);
}

// Vertices in physical strip order, with measured millimeters between them.
struct WingVertex { float x, y; };
constexpr WingVertex wingVertices[] = {
    {0.111f,0.089311f},{0.900f,0.978f},{0.763f,0.672f},
    {0.919f,0.849f},{0.721f,0.546f},{0.910f,0.667f},
    {0.761f,0.410f},{0.849f,0.458f},{0.626f,0.247f},
    {0.732f,0.250f},{0.494f,0.179f},{0.575f,0.110f},
    {0.450f,0.115f},{0.469f,0.056f},{0.394f,0.085f},
    {0.401f,0.040f},{0.322f,0.087f},{0.310f,0.022f},
    {0.271f,0.061f},{0.254f,0.028f},{0.220f,0.061f},
    {0.193f,0.039f},{0.185f,0.068f},{0.161f,0.044f},
    {0.151f,0.075f},{0.122f,0.057f},{0.111f,0.089311f}
};
constexpr unsigned wingLengths[] = {511,141,94,134,77,113,38,116,42,95,
    34,47,23,31,18,34,25,22,16,20,16,13,13,13,11,9};

struct WingLine {
    size_t pixelIndex;
    int fromX, fromY, toX, toY;
};
std::vector<WingLine> wingLines;
struct DisplaySpan { int column, row, width; };
std::vector<DisplaySpan> wingSpans, ledSpans;
struct WingPixel { uint16_t offset, led; bool right; };
std::vector<WingPixel> wingPixels;
std::vector<uint16_t> outlinePixels;
bool renderedOutlineVisible = false;

// TFT_eSprite stores RGB565 in wire byte order, unlike readPixel/color565.
uint16_t spriteColor(uint16_t color) { return uint16_t((color << 8) | (color >> 8)); }

void cacheWingPixels() {
    // Let the actual driver rasterize each line once. Encoded LED ownership
    // preserves clipping, line tie-breaking, and last-writer overlap order.
    static_assert(num_leds_per_strip * 2 < 65535, "LED ownership must fit RGB565");
    wingImage.fillSprite(TFT_BLACK);
    for(unsigned wing=0;wing<2;++wing) {
        for(const auto& line : wingLines)
            wingImage.drawLine(wing ? 319-line.fromX : line.fromX, line.fromY,
                wing ? 319-line.toX : line.toX, line.toY,
                1 + line.pixelIndex + wing*num_leds_per_strip);
    }
    for(int row=0;row<183;++row) {
        int runStart=-1;
        for(int column=0;column<=320;++column) {
            const uint16_t owner=column<320 ? wingImage.readPixel(column,row) : 0;
            if(owner) {
                const unsigned encoded=owner-1;
                wingPixels.push_back({uint16_t(row*320+column),
                    uint16_t(encoded%num_leds_per_strip), encoded>=num_leds_per_strip});
                if(runStart<0) runStart=column;
            } else if(runStart>=0) {
                ledSpans.push_back({runStart,row,column-runStart});
                runStart=-1;
            }
        }
    }
    wingImage.fillSprite(TFT_BLACK);
}
uint32_t lastRenderUs = 0, lastDisplayUs = 0;

void createWingGeometry() {
    const auto& canvas = leftWing;
    constexpr float scale = 177.0f / (0.978f - 0.022f);
    float segmentStart = 0;
    for (size_t segment = 0; segment < sizeof(wingLengths)/sizeof(wingLengths[0]); ++segment) {
        const float segmentEnd = segmentStart + wingLengths[segment];
        const auto& start = wingVertices[segment];
        const auto& end = wingVertices[segment + 1];
        for (size_t index = 0; index < canvas.count; ++index) {
            const float ledStart = 1706.0f * index / canvas.count;
            const float ledEnd = 1706.0f * (index + 1) / canvas.count;
            if (ledEnd <= segmentStart || ledStart >= segmentEnd) continue;
            const float from = (std::max(ledStart, segmentStart) - segmentStart) / wingLengths[segment];
            const float to = (std::min(ledEnd, segmentEnd) - segmentStart) / wingLengths[segment];
            auto screenX = [&](float fraction) {
                const int left = int(153 - (start.x + (end.x-start.x)*fraction - 0.111f)*scale + 0.5f);
                return left;
            };
            auto screenY = [&](float fraction) {
                // Bow the upper edge upward by 25 pixels at its midpoint,
                // keeping both endpoints fixed. Feather edges remain straight.
                const float upperCurve = segment == 0 ? 100.0f * fraction * (1.0f - fraction) : 0.0f;
                return int(3 + (0.978f - start.y - (end.y-start.y)*fraction)*scale - upperCurve + 0.5f);
            };
            wingLines.push_back({index, screenX(from), screenY(from), screenX(to), screenY(to)});
        }
        segmentStart = segmentEnd;
    }
}

void showWing(const RGBWCanvas& canvas, bool right, bool mask = false) {
    uint16_t colors[num_leds_per_strip];
    for (size_t index = 0; index < canvas.count; ++index) {
        const auto pixel = canvas.pixels[index].corrected(canvas.gamma);
        colors[index] = mask ? TFT_WHITE : display.color565(std::min(255, int(pixel.r) + pixel.w),
            std::min(255, int(pixel.g) + pixel.w), std::min(255, int(pixel.b) + pixel.w));
    }
    auto* image=static_cast<uint16_t*>(wingImage.getPointer());
    for(auto& color : colors) color=spriteColor(color);
    for(const auto& pixel : wingPixels)
        if(pixel.right==right) image[pixel.offset]=colors[pixel.led];
}

// Cache runs covering the LED paths and optional outline, including pixels that
// must be cleared when the outline is hidden. Never overwrite the controls.
void createWingSpans() {
    wingImage.fillSprite(TFT_BLACK);
    auto* image=static_cast<uint16_t*>(wingImage.getPointer());
    const uint16_t gray=spriteColor(display.color565(96,96,96));
    for(const auto offset : outlinePixels) image[offset]=gray;
    showWing(leftWing, false, true);
    showWing(rightWing, true, true);
    constexpr int overlapHeight = buttonTop + buttonHeight - 57;
    constexpr int buttonsRight = buttonPositions[2] + buttonWidth;
    size_t pixelCount = 0;
    for (int row = 0; row < 183; ++row) {
        int column = 0;
        while (column < 320) {
            auto covered = [&](int candidate) {
                if (row < overlapHeight && candidate >= buttonPositions[0] && candidate < buttonsRight)
                    return false;
                return wingImage.readPixel(candidate, row) != TFT_BLACK;
            };
            if (!covered(column)) { ++column; continue; }
            const int start = column;
            int end = column++;
            // Small gaps cost less to send than opening another SPI window.
            while (column < 320 && !(row < overlapHeight && column == buttonPositions[0])) {
                if (covered(column)) end = column;
                if (column - end > 4) break;
                ++column;
            }
            wingSpans.push_back({start, row, end - start + 1});
            pixelCount += end - start + 1;
        }
    }
    Serial.printf("Wing preview: %u cached lines, %u spans, %u pixels/frame at 40MHz SPI\n",
        unsigned(wingLines.size()), unsigned(wingSpans.size()), unsigned(pixelCount));
    wingImage.fillSprite(TFT_BLACK);
    wingLines.clear();
    wingLines.shrink_to_fit();
}

// Build a static exterior contour from the actual rasterized LED paths.
void createWingOutline() {
    wingOutline.setColorDepth(16);
    if (!wingOutline.createSprite(320, 183)) {
        Serial.println("Wing outline allocation failed");
        return;
    }
    wingImage.fillSprite(TFT_BLACK);
    showWing(leftWing, false, true);
    showWing(rightWing, true, true);
    constexpr int width = 320, height = 183;
    auto* exterior = static_cast<uint8_t*>(ps_calloc(width * height, sizeof(uint8_t)));
    auto* pending = static_cast<uint16_t*>(ps_malloc(width * height * sizeof(uint16_t)));
    wingOutline.fillSprite(TFT_BLACK);
    if (!exterior || !pending) {
        Serial.println("Wing outline workspace allocation failed");
        free(exterior);
        free(pending);
        return;
    }
    size_t pendingCount = 0;
    auto enqueue = [&](int column, int row) {
        if (column < 0 || column >= width || row < 0 || row >= height) return;
        const int index = row * width + column;
        if (exterior[index] || wingImage.readPixel(column, row) != TFT_BLACK) return;
        exterior[index] = 1;
        pending[pendingCount++] = index;
    };
    for (int column = 0; column < width; ++column) {
        enqueue(column, 0);
        enqueue(column, height - 1);
    }
    for (int row = 0; row < height; ++row) {
        enqueue(0, row);
        enqueue(width - 1, row);
    }
    for (size_t index = 0; index < pendingCount; ++index) {
        const int column = pending[index] % width, row = pending[index] / width;
        enqueue(column - 1, row);
        enqueue(column + 1, row);
        enqueue(column, row - 1);
        enqueue(column, row + 1);
    }
    wingOutline.fillSprite(TFT_BLACK);
    for (int row = 0; row < height; ++row) {
        for (int column = 0; column < width; ++column) {
            if (!exterior[row * width + column]) continue;
            int nearestSquared = 9;
            for (int offsetY = -2; offsetY <= 2; ++offsetY) {
                for (int offsetX = -2; offsetX <= 2; ++offsetX) {
                    const int distanceSquared = offsetX * offsetX + offsetY * offsetY;
                    const int neighborX = column + offsetX, neighborY = row + offsetY;
                    if (distanceSquared > 4 || neighborX < 0 || neighborX >= width ||
                        neighborY < 0 || neighborY >= height) continue;
                    if (wingImage.readPixel(neighborX, neighborY) != TFT_BLACK)
                        nearestSquared = std::min(nearestSquared, distanceSquared);
                }
            }
            if (nearestSquared > 1 && nearestSquared <= 4)
                wingOutline.drawPixel(column, row, display.color565(96, 96, 96));
        }
    }
    free(exterior);
    free(pending);
    for(int row=0;row<183;++row)
        for(int column=0;column<320;++column)
            if(wingOutline.readPixel(column,row)!=TFT_BLACK)
                outlinePixels.push_back(uint16_t(row*320+column));
    // Only the compact offset list is needed after startup.
    wingOutline.deleteSprite();
}

void showWings() {
    if (!wingImage.created()) return;
    const uint32_t drawStarted = micros();
    auto* image=static_cast<uint16_t*>(wingImage.getPointer());
    // Clear only exact LED runs. The static outline is disjoint from these.
    for(const auto& span : ledSpans)
        std::memset(image+span.row*320+span.column,0,span.width*sizeof(uint16_t));
    if(wingOutlineVisible!=renderedOutlineVisible) {
        const uint16_t color=wingOutlineVisible ? spriteColor(display.color565(96,96,96)) : 0;
        for(const auto offset : outlinePixels) image[offset]=color;
        renderedOutlineVisible=wingOutlineVisible;
    }
    showWing(leftWing, false);
    showWing(rightWing, true);
    lastRenderUs = uint32_t(micros() - drawStarted);
    const uint32_t transferStarted = micros();
    display.startWrite();
    for (const auto& span : wingSpans)
        wingImage.pushSprite(span.column, 57 + span.row, span.column, span.row, span.width, 1);
    display.endWrite();
    lastDisplayUs = uint32_t(micros() - transferStarted);
}

}

void setup() {
    Serial.begin(115200);
    bleReady = WingsBLE::begin(255, num_leds_per_strip);
    display.init();
    display.setRotation(1);
    display.fillScreen(TFT_BLACK);
    display.setTextColor(TFT_WHITE, TFT_BLACK);
    if (wingPreview) {
        wingImage.setColorDepth(16);
        if (!wingImage.createSprite(320, 183)) Serial.println("Wing preview allocation failed");
        else {
            createWingGeometry();
            cacheWingPixels();
            createWingOutline();
            createWingSpans();
        }
    } else {
        showHeading();
        showPatternButtons();
    }
    touch.begin();
    touch.setRotation(ROTATION_RIGHT);
    showStatus(connectionStatus());
    showState(Wings::snapshot());
    display.setSwapBytes(true);
    if (!wingPreview) {
        display.drawString("Left",stripX,91,1);
        display.drawString("Right",stripX,121,1);
    }
}

void loop() {
    if(!bleReady) return;
    Wings::poll();
    pollTouch();
    static uint32_t lastFrame=0;
    uint32_t now=micros();
    if(uint32_t(now-lastFrame)<16667) return;
    lastFrame=now;
    uint32_t drawStartedUs=micros();
    Wings::frame(leftWing,rightWing,now);
    uint32_t lastDrawUs=uint32_t(micros()-drawStartedUs);
    int status=connectionStatus();
    if(status!=lastStatus) showStatus(status);
    static uint32_t lastStateDisplay=0;
    if(uint32_t(now-lastStateDisplay)>=250000) {
        lastStateDisplay=now;
        auto state=Wings::snapshot();
        if(state.bytes()!=lastState) showState(state);
    }
    if (wingPreview) showWings();
    else {
        showStrip(leftWing,106);
        showStrip(rightWing,136);
    }
    static uint32_t lastTimingReport=0;
    static uint32_t framesSinceReport=0;
    ++framesSinceReport;
    if(uint32_t(now-lastTimingReport)>=1000000) {
        Serial.printf("Pattern frames=%lu/%lums draw=%luus render=%luus display=%luus frame=%luus\n",
            static_cast<unsigned long>(framesSinceReport),
            static_cast<unsigned long>(uint32_t(now-lastTimingReport)/1000),
            static_cast<unsigned long>(lastDrawUs),
            static_cast<unsigned long>(lastRenderUs),
            static_cast<unsigned long>(lastDisplayUs),
            static_cast<unsigned long>(uint32_t(micros() - drawStartedUs)));
        lastTimingReport=now;
        framesSinceReport=0;
    }

}
#include <Preferences.h>
