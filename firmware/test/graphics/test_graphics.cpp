#include "RGBW_LED.h"
#include <cassert>
#include <cmath>
#include <limits>

int main() {
    // Cached gamma must retain the original rounding at every brightness.
    GammaTable cachedGamma;
    for (unsigned brightness = 0; brightness < 256; ++brightness) {
        cachedGamma.setBrightness(static_cast<uint8_t>(brightness));
        for (size_t index = 0; index < 256; ++index) {
            const auto expected = static_cast<uint8_t>(
                std::pow(index / 255.0f, gammaLED) * brightness + 0.5f);
            assert(cachedGamma.values[index] == expected);
        }
    }
    GammaTable gamma(128);
    auto red = RGBWPixel::fromHSV(360, 1, 1);
    assert(red.r == 255 && red.g == 0 && red.b == 0);
    auto blue = RGBWPixel::fromHSV(-120, 1, 1);
    assert(blue.b == 255 && blue.r == 0);
    auto hardware = RGBWPixel(255, 0, 255, 255).toHardware(gamma);
    const auto* bytes = reinterpret_cast<const uint8_t*>(&hardware);
    assert(bytes[0] == 0 && bytes[1] == 128 && bytes[2] == 128 && bytes[3] == 128);
    assert(hardware.toRGBW().direct);
    assert(hardware.toRGBW().toHardware(gamma).w == 128); // no double correction
    auto raw = RGBWPixel(255, 0, 0, 255, true).toHardware(gamma);
    assert(raw.r == 255 && raw.w == 255);
    auto mixed = colorRed.mixed(colorBlueBright, 0.5f, gamma);
    assert(mixed.direct && mixed.r == 63 && mixed.b == 128);
    assert(colorBlack.mixed(colorWhiteW, 1, gamma).w == 255);
    assert(colorBlack.mixed(colorWhiteW, -1, gamma).w == 0);

    RGBWPixel storage[6];
    storage[0] = storage[5] = colorGreen;
    RGBWCanvas canvas(storage + 1, 4);
    canvas.setDot(colorRed, 1.0f, 1.0f);
    assert(storage[1].r == 128 && storage[2].r == 128);
    assert(storage[3].r == 0);
    canvas.clear();
    canvas.setDot(colorWhiteW, 1.5f, 0.25f);
    assert(storage[2].w == 64);
    canvas.clear();
    canvas.setDot(colorBlue, 0, 2);
    assert(storage[1].b == 255 && storage[2].b == 0);
    canvas.setDot(colorRed, 2, 100, 1, 3);
    assert(storage[1].b == 255 && storage[2].r == 255 && storage[3].r == 255 && storage[4].r == 0);
    canvas.setDot(colorRed, std::numeric_limits<float>::infinity(), 1);
    canvas.setPixel(colorRed, -1);
    canvas.setPixel(colorRed, 4);
    canvas.setPixel(colorRed, std::numeric_limits<std::ptrdiff_t>::max());
    assert(canvas.getPixel(std::numeric_limits<std::ptrdiff_t>::max()) == nullptr);
    canvas.setPixelRange(colorWhiteW, 3, SIZE_MAX);
    assert(storage[4].w == 255);
    assert(storage[0].g == 255 && storage[5].g == 255);
    assert(canvas.getPixel(-1) == nullptr && canvas.getPixel(4) == nullptr);
    RGBWCanvas empty(nullptr, 10);
    empty.clear();
    empty.setDot(colorWhiteW, 0, 2);
    assert(empty.count == 0);
    canvas.drawRainbow(0, -2, 10);
    assert(storage[0].g == 255 && storage[5].g == 255);
    assert(rainbowColor(2, gamma).b == colorPurple.b);
}
