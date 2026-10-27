#pragma once

#include <cstddef>
#include <cstdint>

constexpr size_t numPixelChannels = 4;
constexpr float gammaLED = 2.4f;

struct GammaTable {
    uint8_t values[256]{};
    explicit GammaTable(uint8_t brightness = 0x10);
    void setBrightness(uint8_t brightness);
};

struct HardwarePixel;

// Application color. direct bypasses gamma AND brightness, as in the original.
struct RGBWPixel {
    union {
        struct { uint8_t r, g, b, w; };
        uint8_t col[4];
    };
    bool direct;

    constexpr RGBWPixel(uint8_t red = 0, uint8_t green = 0, uint8_t blue = 0,
                        uint8_t white = 0, bool raw = false)
        : r(red), g(green), b(blue), w(white), direct(raw) {}
    static RGBWPixel fromHSV(float hue, float saturation, float value,
                             uint8_t white = 0, bool direct = false);
    RGBWPixel corrected(const GammaTable& gamma) const;
    RGBWPixel mixed(RGBWPixel other, float fraction, const GammaTable& gamma) const;
    HardwarePixel toHardware(const GammaTable& gamma) const;
};

// SK6812 wire order, exactly four bytes per pixel (no application metadata).
struct HardwarePixel {
    uint8_t g, r, b, w;
    constexpr HardwarePixel(uint8_t red = 0, uint8_t green = 0,
                            uint8_t blue = 0, uint8_t white = 0)
        : g(green), r(red), b(blue), w(white) {}
    static HardwarePixel fromRGBW(const RGBWPixel& pixel, const GammaTable& gamma);
    RGBWPixel toRGBW() const;
};
static_assert(sizeof(HardwarePixel) == 4, "GRBW pixels must be four bytes");

constexpr RGBWPixel colorBlack = RGBWPixel(0, 0, 0);
constexpr RGBWPixel colorWhiteRGB = RGBWPixel(255, 255, 255);
constexpr RGBWPixel colorWhiteW = RGBWPixel(0, 0, 0, 255);
constexpr RGBWPixel colorWhiteRGBW = RGBWPixel(255, 255, 255, 255);
constexpr RGBWPixel colorRed = RGBWPixel(255, 0, 0);
constexpr RGBWPixel colorGreen = RGBWPixel(0, 255, 0);
constexpr RGBWPixel colorBlue = RGBWPixel(0, 0, 255);
constexpr RGBWPixel colorCyan = RGBWPixel(0, 255, 255);
constexpr RGBWPixel colorMagenta = RGBWPixel(255, 0, 255);
constexpr RGBWPixel colorYellow = RGBWPixel(255, 255, 0);
constexpr RGBWPixel colorOrange = RGBWPixel(255, 128, 0);
constexpr RGBWPixel colorPurple = RGBWPixel(128, 0, 255);
constexpr RGBWPixel colorPink = RGBWPixel(255, 192, 203);
constexpr RGBWPixel colorBrown = RGBWPixel(165, 42, 42);
constexpr RGBWPixel colorGray = RGBWPixel(128, 128, 128);

constexpr RGBWPixel colorRedBright = RGBWPixel(255, 0, 0, 0, true);
constexpr RGBWPixel colorGreenBright = RGBWPixel(0, 255, 0, 0, true);
constexpr RGBWPixel colorBlueBright = RGBWPixel(0, 0, 255, 0, true);

constexpr RGBWPixel colorSparkle = RGBWPixel(0, 0, 0, 255, true);
constexpr RGBWPixel colorSparklePlus = RGBWPixel(255, 255, 255, 255, true);


// Non-owning drawing surface. Indices/ranges are clipped; end indices exclusive.
// Storage must outlive the surface. Pixel i occupies [i, i+1).
struct RGBWCanvas {
    RGBWPixel* pixels;
    size_t count;
    GammaTable gamma;

    RGBWCanvas(RGBWPixel* storage, size_t size, uint8_t brightness = 0x10);
    void setLEDBrightness(uint8_t brightness);
    void clear();
    // Signed pointer-sized indexes preserve clipping without narrowing host size_t loops.
    RGBWPixel* getPixel(std::ptrdiff_t index);
    void setPixel(RGBWPixel color, std::ptrdiff_t index);
    void setPixel(RGBWPixel color, int index, int minIndex, int maxIndex);
    void setPixelRange(RGBWPixel color, size_t startIndex = 0, size_t length = SIZE_MAX);
    void setPixelWithOpacity(RGBWPixel color, int index, float opacity,
                             int minIndex, int maxIndex);
    void setDot(RGBWPixel color, float center, float width);
    void setDot(RGBWPixel color, float center, float width, int minIndex, int maxIndex);
    void drawRainbow(float startHue, int startIndex, int endIndex);
    // Caller supplies random values, keeping drawing independent of Arduino.
    void drawSparkles(RGBWPixel color, size_t attempts, int startIndex, int length,
                      uint32_t (*randomValue)());
    void toHardware(HardwarePixel* output, size_t capacity) const;
};

RGBWPixel rainbowColor(float hue, const GammaTable& gamma);
