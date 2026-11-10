#pragma once

#include "RGBW_LED.h"
#include <driver/rmt_tx.h>
#include <driver/rmt_encoder.h>

// Two concurrent RMT channels: left DMA, right interrupt driven. Call from one task only.
// show() snapshots its canvases; they may be edited during transmission.
// A null second canvas reuses the first strip's encoded data for the second strip.
// poll() checks both transfers without waiting. No frames are queued.
class RGBWRMT {
public:
    RGBWRMT() = default;
    ~RGBWRMT();
    RGBWRMT(const RGBWRMT&) = delete;
    RGBWRMT& operator=(const RGBWRMT&) = delete;
    esp_err_t begin(int firstPin, int secondPin, size_t pixelsPerStrip);
    esp_err_t show(const RGBWCanvas& first, const RGBWCanvas* second);
    esp_err_t show(const RGBWCanvas& first, const RGBWCanvas& second) {
        return show(first, &second);
    }
    esp_err_t poll();
    bool busy() const { return active_[0] || active_[1]; }
    // Teardown only: waits for any current transfer before freeing its storage.
    void end();

private:
    void encode(const RGBWCanvas& canvas, rmt_symbol_word_t* output);
    rmt_channel_handle_t channels_[2] = {};
    rmt_encoder_handle_t encoders_[2] = {};
    rmt_symbol_word_t* symbols_[2] = {nullptr, nullptr};
    size_t count_ = 0;
    size_t symbolCount_ = 0;
    bool active_[2] = {};
    bool enabled_[2] = {};
};
