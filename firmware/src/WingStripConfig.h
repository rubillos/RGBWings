#pragma once

#include <cstddef>
#include <cstdint>

constexpr std::uint8_t num_leds_per_strip = 147;

namespace Wings {
struct StripPoint { float x, y; };
struct StripSegment {
    std::size_t firstPixel;
    StripPoint start, end;
};

// Upper edge first, then the ten lit lower feather edges in tip-to-root order.
// Each lower edge ends at a notch. The next LED starts at the next feather
// tip, skipping the unlit edge between the notch and that tip.
inline constexpr StripSegment stripSegments[] = {
    {0,   {0.111f, 0.089311f}, {0.900f, 0.978f}}, // N0 to T13
    {68,  {0.900f, 0.978f},    {0.763f, 0.672f}},
    {82,  {0.919f, 0.849f},    {0.721f, 0.546f}},
    {96,  {0.910f, 0.667f},    {0.761f, 0.410f}},
    {109, {0.849f, 0.458f},    {0.626f, 0.247f}},
    {121, {0.732f, 0.250f},    {0.494f, 0.179f}},
    {132, {0.575f, 0.110f},    {0.450f, 0.115f}},
    {137, {0.469f, 0.056f},    {0.394f, 0.085f}},
    {140, {0.401f, 0.040f},    {0.322f, 0.087f}},
    {143, {0.310f, 0.022f},    {0.271f, 0.061f}},
    {145, {0.254f, 0.028f},    {0.220f, 0.061f}}, // T4 to N3
};
inline constexpr std::size_t stripSegmentCount = sizeof(stripSegments) / sizeof(stripSegments[0]);
inline constexpr float stripTip = float(stripSegments[1].firstPixel) / num_leds_per_strip;

constexpr std::size_t stripBoundary(std::size_t segment, std::size_t count) {
    if (segment == stripSegmentCount) return count;
    return (stripSegments[segment].firstPixel * count + num_leds_per_strip / 2) / num_leds_per_strip;
}
}
