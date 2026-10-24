#pragma once

// ESP32-S3 Pins
constexpr uint8_t pin_strip1 = MISO;
constexpr uint8_t pin_strip2 = MOSI;

// 7-bit I2C Bus Addresses
constexpr uint8_t pin_fuel_gauge1 = 0x36;   // Adafruit MAX17048
constexpr uint8_t i2c_address_translation = 0x40;   // Adafruit LTC4316 default address
constexpr uint8_t pin_fuel_gauge2 = pin_fuel_gauge1 ^ i2c_address_translation;   // 0x76; LTC4316 DIP switches both ON
constexpr uint8_t pin_accelerometer = 0x6A;   // Adafruit LSM6DSOX default; 0x6B with DO high
constexpr uint8_t pin_light_sensor = 0x4A;   // Adafruit MAX44009 default; alternate 0x4B

// LED Strip Info
constexpr uint8_t num_leds_per_strip = 144;   // Number of LEDs per strip
