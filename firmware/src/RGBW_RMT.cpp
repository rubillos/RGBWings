#include "RGBW_RMT.h"

#include <driver/gpio.h>
#include <esp_heap_caps.h>
#include <soc/soc_caps.h>

#if !SOC_RMT_SUPPORT_DMA
#error "RGBW output requires a DMA-capable RMT peripheral"
#endif

RGBWRMT::~RGBWRMT() { end(); }

esp_err_t RGBWRMT::begin(int firstPin, int secondPin, size_t pixelsPerStrip) {
    if (channels_[0]) return ESP_ERR_INVALID_STATE;
    if (!GPIO_IS_VALID_OUTPUT_GPIO(firstPin) || !GPIO_IS_VALID_OUTPUT_GPIO(secondPin) ||
        firstPin == secondPin || pixelsPerStrip == 0 || pixelsPerStrip > 65535)
        return ESP_ERR_INVALID_ARG;
    count_ = pixelsPerStrip;
    symbolCount_ = count_ * 32 + 1;
    const int pins[] = {firstPin, secondPin};
    for (int strip = 0; strip < 2; ++strip) {
        symbols_[strip] = static_cast<rmt_symbol_word_t*>(heap_caps_malloc(
            symbolCount_ * sizeof(rmt_symbol_word_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
        if (!symbols_[strip]) { end(); return ESP_ERR_NO_MEM; }

        rmt_tx_channel_config_t config = {};
        config.gpio_num = static_cast<gpio_num_t>(pins[strip]);
        config.clk_src = RMT_CLK_SRC_DEFAULT;
        config.resolution_hz = 20000000; // 50 ns ticks
        // Two 48-symbol hardware blocks give the non-DMA ISR more refill time.
        // Leave a TX block free for the onboard status NeoPixel.
        config.mem_block_symbols = strip == 0 ? 1024 : 96;
        config.trans_queue_depth = 1;
        config.flags.with_dma = strip == 0;
        esp_err_t result = rmt_new_tx_channel(&config, &channels_[strip]);
        if (result != ESP_OK) { end(); return result; }
        rmt_copy_encoder_config_t encoderConfig = {};
        result = rmt_new_copy_encoder(&encoderConfig, &encoders_[strip]);
        if (result != ESP_OK) { end(); return result; }
        result = rmt_enable(channels_[strip]);
        if (result != ESP_OK) { end(); return result; }
        enabled_[strip] = true;
    }
    return ESP_OK;
}

void RGBWRMT::encode(const RGBWCanvas& canvas, rmt_symbol_word_t* output) {
    size_t index = 0;
    for (size_t i = 0; i < count_; ++i) {
        HardwarePixel pixel = canvas.pixels[i].toHardware(canvas.gamma);
        const uint8_t bytes[] = {pixel.g, pixel.r, pixel.b, pixel.w};
        for (uint8_t value : bytes) {
            for (int bit = 7; bit >= 0; --bit) {
                bool one = value & (1u << bit);
                rmt_symbol_word_t symbol = {};
                // SK6812: 0 = 300 ns high / 900 ns low;
                //          1 = 600 ns high / 600 ns low.
                symbol.level0 = 1;
                symbol.duration0 = one ? 12 : 6;
                symbol.level1 = 0;
                symbol.duration1 = one ? 12 : 18;
                output[index++] = symbol;
            }
        }
    }
    // Explicit 100 us reset/latch low, included in completion detection.
    rmt_symbol_word_t reset = {};
    reset.duration0 = 1000;
    reset.duration1 = 1000;
    output[index] = reset;
}

esp_err_t RGBWRMT::show(const RGBWCanvas& first, const RGBWCanvas* second) {
    if (!enabled_[0] || !enabled_[1] || busy()) return ESP_ERR_INVALID_STATE;
    if (!first.pixels || first.count != count_ ||
        (second && (!second->pixels || second->count != count_)))
        return ESP_ERR_INVALID_ARG;
    encode(first, symbols_[0]);
    if (second) encode(*second, symbols_[1]);

    rmt_transmit_config_t config = {};
    config.flags.eot_level = 0;
    for (int strip = 0; strip < 2; ++strip) {
        const auto* payload = symbols_[second ? strip : 0];
        esp_err_t result = rmt_transmit(channels_[strip], encoders_[strip], payload,
                                        symbolCount_ * sizeof(rmt_symbol_word_t), &config);
        if (result != ESP_OK) return result;
        active_[strip] = true;
    }
    return ESP_OK;
}

esp_err_t RGBWRMT::poll() {
    if (!channels_[0]) return ESP_ERR_INVALID_STATE;
    for (int strip = 0; strip < 2; ++strip) {
        if (!active_[strip]) continue;
        esp_err_t result = rmt_tx_wait_all_done(channels_[strip], 0);
        if (result == ESP_ERR_TIMEOUT) continue;
        if (result != ESP_OK) return result;
        active_[strip] = false;
    }
    return ESP_OK;
}

void RGBWRMT::end() {
    for (int strip = 0; strip < 2; ++strip) {
        if (enabled_[strip]) {
            rmt_tx_wait_all_done(channels_[strip], -1);
            rmt_disable(channels_[strip]);
            enabled_[strip] = false;
        }
        if (channels_[strip]) {
            rmt_del_channel(channels_[strip]);
            channels_[strip] = nullptr;
        }
        if (encoders_[strip]) {
            rmt_del_encoder(encoders_[strip]);
            encoders_[strip] = nullptr;
        }
        active_[strip] = false;
    }
    // Mirrored transfers may both reference the first buffer.
    for (auto& buffer : symbols_) { heap_caps_free(buffer); buffer = nullptr; }
}
