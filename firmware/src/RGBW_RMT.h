#pragma once

#include "RGBW_LED.h"
#include <driver/rmt_tx.h>
#include <driver/rmt_encoder.h>

// One DMA RMT channel shared by two wings. Call from one task only.
// show() snapshots its canvases; they may be edited during transmission.
// A null second canvas mirrors one DMA transfer onto both GPIOs.
// Otherwise poll() advances to the second strip without waiting. No frames are queued.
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
    bool busy() const { return active_ >= 0; }
    // Teardown only: waits for any current transfer before freeing its storage.
    void end();

private:
    esp_err_t transmit(int strip);
    void encode(const RGBWCanvas& canvas, rmt_symbol_word_t* output);
    rmt_channel_handle_t channel_ = nullptr;
    rmt_encoder_handle_t encoder_ = nullptr;
    rmt_symbol_word_t* symbols_[2] = {nullptr, nullptr};
    int pins_[2] = {};
    size_t count_ = 0;
    size_t symbolCount_ = 0;
    int active_ = -1;
    bool enabled_ = false;
    bool mirrored_ = false;
};
