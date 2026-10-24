# RGBW Wings

Two detachable, 3D-printed wings with addressable RGBW LEDs, controlled by an
ESP32-S3 and a SwiftUI iPhone app. The controller generates animations locally;
the app selects patterns, adjusts brightness and speed, and displays both
battery charge levels over Bluetooth Low Energy (BLE).

## Current status

Both firmware targets use the same pattern renderer and BLE command handler.
Rainbow is the startup pattern. White, Red, Green, Wave, Fire, Sparkles, Flash, Zig Zag, Flap, Campfire, and Off
are selectable from the iPhone. Patterns own mirroring and speed capabilities;
the app hides speed controls for static patterns. Brightness is global and the
app remembers speed per pattern. Battery gauges remain unavailable.

The physical controller renders RGBW output through nonblocking RMT DMA. The
Hoysund test device renders identical logical frames into two 144-pixel TFT
strips (each LED is 2 x 8 screen pixels). Both target 60 Hz and keep running when
BLE disconnects. Actual frame timing and physical feather mapping need hardware
verification. Wave/Fire currently assume index 0 is the upper root, halfway is the tip, and the end is the lower root.

The shared protocol is now version 5. Update the iPhone and both boards together;
earlier protocol peers are incompatible. No user-selectable mirroring/mode remains.

## Project layout

```text
RGBWings/
├── AGENTS.md                 Development rules and hardware architecture
├── README.md                 Project overview and build instructions
├── firmware/
│   ├── platformio.ini       PlatformIO board and framework configuration
│   ├── src/
│   │   ├── main.cpp         Firmware entry point
│   │   └── hardware-defs.h  Hardware pins and I2C addresses
│   ├── include/             Project headers
│   ├── lib/                 Project-local libraries
│   └── test/                Firmware tests
├── test_module/             Hoysund display, shared renderer and BLE
├── ios/
│   ├── RGBWingsApp/         SwiftUI app sources and assets
│   └── RGBWingsApp.xcodeproj/
└── protocol/
    ├── BLEProtocol.md      Version 5 BLE GATT and message contract
    └── commands.json       Machine-readable protocol constants and commands
```

## Hardware

- Adafruit QT Py ESP32-S3 with 4 MB flash and 2 MB PSRAM.
- Two SK6812 RGBW strips, approximately 2 m per wing at 144 LEDs/m.
- Two 3.7 V, 6600 mAh batteries, each with a Pololu U3V70F5 5 V regulator.
- Two MAX17048 fuel gauges; one uses an LTC4316 I2C address translator.
- LSM6DSOX accelerometer/gyro and MAX44009 ambient light sensor.
- NeoPixel Driver BFF boards for LED data level shifting.

Opposite physical LED installation directions give both wings matching logical
indices. Physical regulator-enable switches control power independently of
firmware. The wings are not intended to operate while charging.

See [AGENTS.md](AGENTS.md) for the full architecture. Pin assignments live in
[hardware-defs.h](firmware/src/hardware-defs.h) and require approval to change.
The current I2C address definitions contain placeholders and need verification
before hardware integration.

## Build the firmware

Install PlatformIO Core, or the PlatformIO extension for VS Code. Run these
commands from the project root:

```sh
pio run --project-dir firmware
pio run --project-dir firmware --target upload
pio device monitor --project-dir firmware
```

The configured environment is `adafruit_qtpy_esp32s3_n4r2`, pinned to pioarduino
55.03.35 (Arduino 3.3.5) for the IDF 5 RMT DMA and GPIO switching APIs. Uploading requires the board to be connected over USB. Serial
monitor runs at 115200 baud, matching the firmware.

## Verify BLE advertising (development step 2)

For development on the Hoysund 2.8-inch ESP32-S3 display module, use the separate
[test_module project](test_module/README.md). It compiles the same BLE source as
the wing firmware and displays live connection status.

After uploading the firmware, use nRF Connect on a physical iPhone:

1. Power or reset the ESP32-S3. No serial monitor connection is required.
2. Scan for `RGBWings`. Its advertising data should include service UUID
   `9c7a0000-6e89-4b4a-a2c4-3f9049e62410`; the name is in the scan response.
3. Connect and discover services. Confirm that UUID is present as a primary
   service. Discover Command (write), Result (read/indicate), State (read/notify),
   Batteries (read/notify), and Pattern catalog (read). Read the initial values
   listed in `protocol/BLEProtocol.md`; standard BLE services may also appear.
4. Disconnect and scan again. The device should advertise again.

Serial output reports advertising startup or initialization failure. BLE starts
independently of LED initialization, so an LED error does not prevent discovery.
Radio advertising and GATT discovery still require verification on hardware.

## Build the iPhone app

Open `ios/RGBWingsApp.xcodeproj` in Xcode and select the `RGBWingsApp` scheme.
Choose a simulator for UI development or a physical iPhone for BLE integration.
Configure a development team and a unique bundle identifier for device builds.

The project currently sets its iOS deployment target to **27.0**; use an Xcode
SDK and device/simulator compatible with that target, or intentionally adjust
the target to the supported OS version before building.

An unsigned simulator build can be requested from the project root:

```sh
xcodebuild -project ios/RGBWingsApp.xcodeproj \
  -scheme RGBWingsApp \
  -destination 'generic/platform=iOS Simulator' \
  -derivedDataPath /tmp/RGBWings-DerivedData \
  CODE_SIGNING_ALLOWED=NO build
```

See [iOS setup and testing](ios/README.md) for physical-device instructions,
protocol checks, and current firmware limitations.

## Shared protocol and development

Read [BLEProtocol.md](protocol/BLEProtocol.md) alongside
[commands.json](protocol/commands.json) before implementing BLE on either
platform. Update both files and both implementations together when changing
commands. Build both projects after cross-platform code changes.

Keep animation rendering nonblocking, preserve RGBW and fractional/subpixel
drawing, and poll batteries independently of animation rendering. Animations
must continue when the iPhone disconnects. Support both synchronized output and
independent wing settings.

## RGBW drawing and output

`firmware/src/RGBW_LED.h` declares all color and drawing methods. `RGBWPixel`
contains RGBW application channels and a `direct` flag; `HardwarePixel` contains
four bytes in SK6812 GRBW wire order. `RGBWPixel::fromHSV`, `corrected`, `mixed`,
and `toHardware` replace the old standalone color helpers. A `GammaTable`
applies gamma 2.4 and brightness to all four channels. As in the original code,
`direct=true` bypasses both gamma and brightness.

Each `RGBWCanvas` uses caller-owned pixel storage and has its own brightness.
It supports fills, opacity, fractional-width dots, rainbow drawing, and sparkles.
Dot coordinates use pixel intervals `[i, i+1)`; ranges are clipped with exclusive
end indices. `rainbowColor` and `perlinNoise` remain available. Trolley-specific
upper/lower strip mapping, motor, HomeKit, audio, and animation themes were removed.

`RGBW_RMT.h` declares the output interface. `RGBWRMT::begin` allocates one
DMA-enabled RMT channel shared by both strip pins. `show(leftWing, rightWing)`
snapshots both canvases and starts the first strip; call `poll()` regularly to
start the second when the first finishes. Pass `show(leftWing, nullptr)` to
route the same RMT signal to both output pins through the GPIO matrix, encoding
and transmitting the first canvas only once. `poll()` marks that shared transfer
complete without starting a second transfer. The two modes can alternate between
frames; the reference overload above still supports independent canvases.
Submit another frame only when
`busy()` is false. Both strips must match the configured pixel count. Check all
returned error codes. Use these methods from one task. `end()` waits for an
in-flight transfer and is intended only for teardown, outside the animation loop.

The driver sends GRBW, most-significant bit first, with a 100 microsecond latch
interval. It keeps immutable pre-encoded symbols in internal RAM during each
transfer (about 37 KB for two 144-pixel strips, plus the 4 KB DMA buffer).
Hardware pins and the current 144-pixel count remain in `hardware-defs.h`.
Electrical timing and strip output still need verification on the actual hardware.
The DMA API is documented in the [Espressif RMT guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/rmt.html).

Example after initialization, when the driver is idle:

```cpp
leftWing.clear();
leftWing.setDot(colorRed, 12.5f, 2.0f);
rightWing.drawRainbow(0.0f, 0, num_leds_per_strip);
esp_err_t result = strips.show(leftWing, rightWing);
```

Host graphics checks (no hardware required):

```sh
c++ -std=c++17 -Wall -Wextra -fsanitize=address,undefined \
  -I firmware/src firmware/src/RGBW_LED.cpp \
  firmware/test/graphics/test_graphics.cpp -o /tmp/rgbw-graphics-test
/tmp/rgbw-graphics-test
```
