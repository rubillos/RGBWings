#include "RGBW_LED.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {
float unit(float x) { return std::isfinite(x) ? std::max(0.0f, std::min(1.0f, x)) : 0.0f; }
uint8_t byte(float x) { return static_cast<uint8_t>(unit(x) * 255.0f); }
}

GammaTable::GammaTable(uint8_t brightness) { setBrightness(brightness); }
void GammaTable::setBrightness(uint8_t brightness) {
    for (int i = 0; i < 256; ++i)
        values[i] = static_cast<uint8_t>(std::pow(i / 255.0f, gammaLED) * brightness + 0.5f);
}

RGBWPixel RGBWPixel::fromHSV(float h, float s, float v, uint8_t w, bool direct) {
    h = std::isfinite(h) ? std::fmod(h, 360.0f) : 0.0f;
    if (h < 0) h += 360.0f;
    s = unit(s); v = unit(v);
    float c = v * s;
    float x = c * (1 - std::fabs(std::fmod(h / 60.0f, 2.0f) - 1));
    float m = v - c;
    float r = 0, g = 0, b = 0;
    if (h < 60) { r = c; g = x; }
    else if (h < 120) { r = x; g = c; }
    else if (h < 180) { g = c; b = x; }
    else if (h < 240) { g = x; b = c; }
    else if (h < 300) { r = x; b = c; }
    else { r = c; b = x; }
    return RGBWPixel(byte(r+m), byte(g+m), byte(b+m), w, direct);
}
RGBWPixel RGBWPixel::corrected(const GammaTable& gamma) const {
    return direct ? *this : RGBWPixel(gamma.values[r], gamma.values[g], gamma.values[b], gamma.values[w], true);
}
RGBWPixel RGBWPixel::mixed(RGBWPixel other, float fraction, const GammaTable& gamma) const {
    RGBWPixel first = *this;
    if (first.direct != other.direct) {
        first = first.corrected(gamma);
        other = other.corrected(gamma);
    }
    RGBWPixel result;
    // Retain the original fixed-point blend weights.
    unsigned weight = static_cast<unsigned>(std::min(unit(fraction) * 256.0f, 255.0f));
    for (size_t i = 0; i < numPixelChannels; ++i)
        result.col[i] = (first.col[i] * (255 - weight) + other.col[i] * weight) / 255;
    result.direct = first.direct && other.direct;
    return result;
}
HardwarePixel RGBWPixel::toHardware(const GammaTable& gamma) const {
    return HardwarePixel::fromRGBW(*this, gamma);
}
HardwarePixel HardwarePixel::fromRGBW(const RGBWPixel& pixel, const GammaTable& gamma) {
    auto c = pixel.corrected(gamma);
    return HardwarePixel(c.r, c.g, c.b, c.w);
}
RGBWPixel HardwarePixel::toRGBW() const { return RGBWPixel(r, g, b, w, true); }

RGBWCanvas::RGBWCanvas(RGBWPixel* storage, size_t size, uint8_t brightness)
    : pixels(storage), count(storage ? size : 0), gamma(brightness) {}
void RGBWCanvas::setLEDBrightness(uint8_t brightness) { gamma.setBrightness(brightness); }
void RGBWCanvas::clear() { setPixelRange(colorBlack); }
RGBWPixel* RGBWCanvas::getPixel(int index) {
    return index >= 0 && static_cast<size_t>(index) < count ? &pixels[index] : nullptr;
}
void RGBWCanvas::setPixel(RGBWPixel color, int index) {
    if (auto p = getPixel(index)) *p = color;
}
void RGBWCanvas::setPixel(RGBWPixel color, int index, int minIndex, int maxIndex) {
    if (index >= minIndex && index < maxIndex) setPixel(color, index);
}
void RGBWCanvas::setPixelRange(RGBWPixel color, size_t start, size_t length) {
    if (start >= count) return;
    size_t end = start + std::min(length, count - start);
    for (size_t i = start; i < end; ++i) pixels[i] = color;
}
void RGBWCanvas::setPixelWithOpacity(RGBWPixel color, int index, float opacity, int minIndex, int maxIndex) {
    if (index < minIndex || index >= maxIndex || !(opacity > 0)) return;
    if (auto p = getPixel(index)) *p = opacity >= 1 ? color : p->mixed(color, opacity, gamma);
}
void RGBWCanvas::setDot(RGBWPixel color, float center, float width) {
    setDot(color, center, width, 0, static_cast<int>(count));
}
void RGBWCanvas::setDot(RGBWPixel color, float center, float width, int minIndex, int maxIndex) {
    if (!std::isfinite(center) || !std::isfinite(width) || width <= 0) return;
    float left = std::max(center - width * 0.5f, float(std::max(0, minIndex)));
    float right = std::min(center + width * 0.5f, float(std::min(static_cast<int>(count), maxIndex)));
    if (right <= left) return;
    for (int i = static_cast<int>(std::floor(left)); i < static_cast<int>(std::ceil(right)); ++i) {
        float coverage = std::min(right, float(i+1)) - std::max(left, float(i));
        setPixelWithOpacity(color, i, coverage, minIndex, maxIndex);
    }
}
void RGBWCanvas::drawRainbow(float hue, int start, int end) {
    if (end <= start) return;
    for (int i = std::max(0, start); i < std::min(static_cast<int>(count), end); ++i)
        setPixel(RGBWPixel::fromHSV(hue + (float(i) - start) / (float(end) - start) * 360, 1, 1), i);
}
void RGBWCanvas::drawSparkles(RGBWPixel color, size_t attempts, int start, int length, uint32_t (*randomValue)()) {
    if (!randomValue || length <= 0) return;
    int first = std::max(0, start);
    int end = static_cast<int>(std::min<int64_t>(count, int64_t(start) + length));
    if (end <= first) return;
    std::vector<bool> used(end - first + 2, false);
    for (size_t i = 0; i < attempts; ++i) {
        if (randomValue() % 1000 >= 10) continue;
        size_t offset = randomValue() % (end - first);
        if (!used[offset] && !used[offset+1] && !used[offset+2]) {
            used[offset+1] = true;
            setPixel(color, first + offset);
        }
    }
}
void RGBWCanvas::toHardware(HardwarePixel* output, size_t capacity) const {
    if (!output) return;
    for (size_t i = 0; i < std::min(count, capacity); ++i) output[i] = pixels[i].toHardware(gamma);
}
RGBWPixel rainbowColor(float hue, const GammaTable& gamma) {
    const RGBWPixel colors[] = {colorRed, colorOrange, colorYellow, colorGreen, colorBlue, colorPurple};
    float segment = std::max(0.0f, unit(hue) * 6 - 0.5f);
    int first = std::min(5, static_cast<int>(segment));
    return colors[first].mixed(colors[std::min(5, first+1)], segment-first, gamma);
}

float perlinNoise(float x, float y) {
	// 2D gradient noise with deterministic hashing and quintic smoothing.
	auto fade = [](float t) {
		return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
	};

	auto lerp = [](float a, float b, float t) {
		return a + (b - a) * t;
	};

	auto hash2D = [](int32_t ix, int32_t iy) {
		uint32_t h = (uint32_t)ix * 374761393u + (uint32_t)iy * 668265263u;
		h = (h ^ (h >> 13u)) * 1274126177u;
		return h ^ (h >> 16u);
	};

	auto grad = [](uint32_t h, float dx, float dy) {
		switch (h & 7u) {
			case 0: return  dx + dy;
			case 1: return -dx + dy;
			case 2: return  dx - dy;
			case 3: return -dx - dy;
			case 4: return  dx;
			case 5: return -dx;
			case 6: return  dy;
			default: return -dy;
		}
	};

	int32_t x0 = (int32_t)floorf(x);
	int32_t y0 = (int32_t)floorf(y);
	int32_t x1 = x0 + 1;
	int32_t y1 = y0 + 1;

	float tx = x - (float)x0;
	float ty = y - (float)y0;

	float n00 = grad(hash2D(x0, y0), tx, ty);
	float n10 = grad(hash2D(x1, y0), tx - 1.0f, ty);
	float n01 = grad(hash2D(x0, y1), tx, ty - 1.0f);
	float n11 = grad(hash2D(x1, y1), tx - 1.0f, ty - 1.0f);

	float u = fade(tx);
	float v = fade(ty);

	float nx0 = lerp(n00, n10, u);
	float nx1 = lerp(n01, n11, u);
	float nxy = lerp(nx0, nx1, v);

	// Normalized to 0..1 for easier use in brightness/opacity calculations.
	return std::max(0.0f, std::min(1.0f, nxy * 0.5f + 0.5f));
}

