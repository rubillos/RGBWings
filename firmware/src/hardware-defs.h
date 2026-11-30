#pragma once

#include <Wire.h>

#include "WingStripConfig.h"

// The onboard STEMMA QT connector uses SDA1/SCL1 on the QT Py.
inline TwoWire& sensorWire = Wire1;

// I2C Routing (SDA/SCL)
//   5-port I2C hub
//     +-- ESP32-S3
//     +-- Accelerometer / gyro (LSM6DSOX)
//     +-- Ambient light sensor (MAX44009)
//     +-- Left wing:  Address translator (LTC4316)
//     |                +-- Left fuel gauge (MAX17048)
//     |                      +-- Left current sensor (INA237)
//     +-- Right wing: Right fuel gauge (MAX17048)
//                      +-- Right current sensor (INA237)

// Power Routing
// Left wing:
//   Left battery (3.7V, 6600mAh)
//       +--> Left fuel gauge (Adafruit MAX17048) --> GND
//       v
//   Left current sensor (INA237)
//       +<-- [Left charger: BAT | USB IN] <-- Left USB-C VBUS (5V)
//       v
//   Left 5V booster (U3V70F5)
//       EN <-- Power switch
//       +--> Left 1N4001 anode
//       +--> Left LED connector --> Left LED strip (SK6812 RGBW)
//
// Right wing:
//   Right battery (3.7V, 6600mAh)
//       +--> Right fuel gauge (Adafruit MAX17048) --> GND
//       v
//   Right current sensor (INA237)
//       +<-- [Right charger: BAT | USB IN] <-- Right USB-C VBUS (5V)
//       v
//   Right 5V booster (U3V70F5)
//       EN <-- Power switch
//       +--> Right 1N4001 anode
//       +--> Right LED connector --> Right LED strip (SK6812 RGBW)
//
// ESP32 supply:
//   Left 5V booster  --> 1N4001 --+
//                               +--> QT Py ESP32-S3 5V pin
//   Right 5V booster --> 1N4001 --+
//
// Two 1N4001 diodes on a small breadboard combine the booster outputs.
// Each anode connects to its own booster output. Both cathodes
// join at the QT Py 5V pin. Either booster can power the controller.
// The diodes block supply backfeed from the QT Py into a disabled booster rail.
// Each LED strip receives power directly from its own booster output.
//
// Each current sensor is in the battery-positive path, between the fuel-gauge
// tap and the shared connection to the charger battery terminal / booster input.
// Connect IN+ to the battery side and IN- to the charger/booster junction.
// Sensors therefore measure battery-side current, including charging current
// in the opposite direction, rather than the regulated 5V LED-strip current.
// Each fuel gauge connects across its battery's positive terminal and GND.
//
// Common ground connects both power paths and the ESP32-S3.
// Wings are not operated while charging.

// ESP32-S3 Pins
constexpr uint8_t pin_strip_1 = MISO;
constexpr uint8_t pin_strip_2 = MOSI;

// 7-bit I2C Bus Addresses
constexpr uint8_t i2c_address_translation = 0x70;   // LTC4316 XOR mask on the assembled board

constexpr uint8_t i2c_fuel_gauge_1 = 0x36;   // Adafruit MAX17048
constexpr uint8_t i2c_fuel_gauge_2 = i2c_fuel_gauge_1 ^ i2c_address_translation;

constexpr uint8_t i2c_current_sense_1 = 0x40;   // Adafruit INA237 default address
constexpr uint8_t i2c_current_sense_2 = i2c_current_sense_1 ^ i2c_address_translation;

constexpr uint8_t i2c_accelerometer = 0x6A;   // Adafruit LSM6DSOX default; 0x6B with DO high
constexpr uint8_t i2c_light_sensor = 0x4A;   // Adafruit MAX44009 default; alternate 0x4B

#ifdef WINGS_TEST_DEVICE
// Hoysund external I2C connector shares Wire with FT6336 touch and audio.
constexpr uint8_t pin_test_sda = 16;
constexpr uint8_t pin_test_scl = 15;
constexpr uint8_t i2c_test_accelerometer = 0x6B; // LSM9DS1; alternate 0x6A
#endif
