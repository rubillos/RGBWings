#include "RGBW_RMT.h"

#include <driver/gpio.h>
#include <esp_heap_caps.h>
#include <esp_rom_gpio.h>
#include <soc/gpio_sig_map.h>
#include <soc/soc_caps.h>

#if !SOC_RMT_SUPPORT_DMA
#error "RGBW output requires a DMA-capable RMT peripheral"
#endif

RGBWRMT::~RGBWRMT() { end(); }

esp_err_t RGBWRMT::begin(int firstPin, int secondPin, size_t pixelsPerStrip) {
    if (channel_) return ESP_ERR_INVALID_STATE;
    if (!GPIO_IS_VALID_OUTPUT_GPIO(firstPin) || !GPIO_IS_VALID_OUTPUT_GPIO(secondPin) ||
        firstPin == secondPin || pixelsPerStrip == 0 || pixelsPerStrip > 65535)
        return ESP_ERR_INVALID_ARG;
    pins_[0] = firstPin;
    pins_[1] = secondPin;
    count_ = pixelsPerStrip;
    symbolCount_ = count_ * 32 + 1;
    for (int i = 0; i < 2; ++i) {
        gpio_set_direction(static_cast<gpio_num_t>(pins_[i]), GPIO_MODE_OUTPUT);
        gpio_set_level(static_cast<gpio_num_t>(pins_[i]), 0);
        symbols_[i] = static_cast<rmt_symbol_word_t*>(heap_caps_malloc(
            symbolCount_ * sizeof(rmt_symbol_word_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
        if (!symbols_[i]) { end(); return ESP_ERR_NO_MEM; }
    }
    rmt_tx_channel_config_t config = {};
    config.gpio_num = static_cast<gpio_num_t>(firstPin);
    config.clk_src = RMT_CLK_SRC_DEFAULT;
    config.resolution_hz = 20000000; // 50 ns ticks
    config.mem_block_symbols = 1024;
    config.trans_queue_depth = 1;
    config.flags.with_dma = true;
    esp_err_t result = rmt_new_tx_channel(&config, &channel_);
    if (result != ESP_OK) { end(); return result; }
    rmt_copy_encoder_config_t encoderConfig = {};
    result = rmt_new_copy_encoder(&encoderConfig, &encoder_);
    if (result != ESP_OK) { end(); return result; }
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

esp_err_t RGBWRMT::transmit(int strip) {
    esp_err_t result;
    if (enabled_) {
        result = rmt_disable(channel_);
        if (result != ESP_OK) return result;
        enabled_ = false;
    }
    result = rmt_tx_switch_gpio(channel_, static_cast<gpio_num_t>(pins_[strip]), false);
    if (result != ESP_OK) return result;
    gpio_num_t otherPin = static_cast<gpio_num_t>(pins_[1 - strip]);
    gpio_set_level(otherPin, 0);
    if (mirrored_) {
        // Read the signal selected by the driver rather than hardcoding an RMT
        // channel index. Fan out that same signal through the GPIO matrix.
        gpio_io_config_t io = {};
        result = gpio_get_io_config(static_cast<gpio_num_t>(pins_[strip]), &io);
        if (result != ESP_OK) return result;
        esp_rom_gpio_connect_out_signal(otherPin, io.sig_out, false, false);
    } else {
        // Also removes the fan-out when switching back to independent frames.
        esp_rom_gpio_connect_out_signal(otherPin, SIG_GPIO_OUT_IDX, false, false);
    }
    result = gpio_set_direction(otherPin, GPIO_MODE_OUTPUT);
    if (result != ESP_OK) return result;
    result = rmt_enable(channel_);
    if (result != ESP_OK) return result;
    enabled_ = true;
    rmt_transmit_config_t config = {};
    config.flags.eot_level = 0;
    result = rmt_transmit(channel_, encoder_, symbols_[strip],
                          symbolCount_ * sizeof(rmt_symbol_word_t), &config);
    if (result == ESP_OK) active_ = strip;
    return result;
}

esp_err_t RGBWRMT::show(const RGBWCanvas& first, const RGBWCanvas* second) {
    if (!channel_ || busy()) return ESP_ERR_INVALID_STATE;
    if (!first.pixels || first.count != count_ ||
        (second && (!second->pixels || second->count != count_)))
        return ESP_ERR_INVALID_ARG;
    encode(first, symbols_[0]);
    mirrored_ = second == nullptr;
    if (second) encode(*second, symbols_[1]);
    return transmit(0);
}

esp_err_t RGBWRMT::poll() {
    if (!channel_) return ESP_ERR_INVALID_STATE;
    if (!busy()) return ESP_OK;
    esp_err_t result = rmt_tx_wait_all_done(channel_, 0);
    if (result == ESP_ERR_TIMEOUT) return ESP_OK;
    if (result != ESP_OK) return result;
    int completed = active_;
    active_ = -1;
    return completed == 0 && !mirrored_ ? transmit(1) : ESP_OK;
}

void RGBWRMT::end() {
    if (channel_) {
        if (enabled_) {
            rmt_tx_wait_all_done(channel_, -1);
            rmt_disable(channel_);
        }
        // The RMT driver only owns its selected pin, not the mirrored route.
        // Detach both before releasing the peripheral so neither follows reuse.
        for (int pin : pins_) {
            gpio_set_level(static_cast<gpio_num_t>(pin), 0);
            esp_rom_gpio_connect_out_signal(pin, SIG_GPIO_OUT_IDX, false, false);
            gpio_set_direction(static_cast<gpio_num_t>(pin), GPIO_MODE_OUTPUT);
        }
        rmt_del_channel(channel_);
        channel_ = nullptr;
    }
    if (encoder_) { rmt_del_encoder(encoder_); encoder_ = nullptr; }
    for (auto& buffer : symbols_) { heap_caps_free(buffer); buffer = nullptr; }
    active_ = -1;
    enabled_ = false;
    mirrored_ = false;
}
