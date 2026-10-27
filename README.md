# RGBW Wings

Two detachable, 3D-printed wings with addressable RGBW LEDs, controlled by an
ESP32-S3 and a SwiftUI iPhone app. The controller generates animations locally;
the app selects patterns, adjusts brightness and speed, and displays both
battery charge levels over Bluetooth Low Energy (BLE).

## Current status

Both firmware targets share the pattern renderer, BLE command handler, and
39-pattern catalog. Wobble is the startup pattern, with speed at 100%.
The main controller starts at brightness 64/255 (about 25%); the test display
starts at 255/255 (100%). Settings survive disconnects and reset on reboot.
Brightness is global; the app remembers speed per controller and pattern.
Mirroring is defined by each pattern. Only Align and Off hide the speed slider.

The catalog is alphabetical, followed by Align, Feather Test, and Off:
Aurora, Bay Bridge, Boing, Butterfly Heartbeat, Campfire, Center Ripple,
Color Tide, Comet, Embers, Feather Chase, Fire, Flap, Flash, FlowField,
Green, Heartbeat, Horizon, Lightning, Lines, Northern Lights, Pacifica, Panorama Wave,
Particles, Pendulum, Prism, Rain, Rainbow, Red, Sparkles, Split and Rejoin,
Twinkle Constellation, TwinkleFox, Wave, White, Wobble, Zig Zag, Align,
Feather Test, and Off.
White, Red, and Green breathe; white output uses the dedicated W channel.
Align colors individual physical segments, and Feather Test lights successive
feathers using measured segment lengths.

Particles (ID 31) runs in one continuous loop across both wings. It spawns its first particle immediately, then adds a particle every simulation second, up to 10 active cyan particles total (three times the original width), with alternating initial directions on each successful spawn, random position and speed (0.08–0.28 strip lengths/s), and acceleration in the same direction as initial velocity (0.003–0.12 strip lengths/s²). The loop follows the left strip forward and the right strip backward, joining corresponding roots at both ends. Particles and explosion flashes cross these joins continuously, with no speed cap. Opposing particles meeting with a combined closing speed of at least 1.80 strip lengths/s are consumed in a broad, soft-edged red flash (eight times the original width; four times the previous width) that expands and fades over 2.4 simulation seconds. Swept collision detection includes crossings between frames and across multiple loop laps. New particles refill the available slots. Speed control scales motion, spawning, and flash timing; at 100% spawning occurs every second.

Adjust is a separate mapping override, with a White/Red/Green/Blue selector and
hold-to-repeat pixel controls. Both boards report 246 LEDs per strip, so valid
indices are 0–245. Done restores the selected pattern. The app scans for a
controller when disconnected and reads its current settings on reconnect;
automatic reconnection to the previous device is not implemented.

The main controller samples both MAX17048 fuel gauges once per second and
reports their charge percentages through BLE and Serial. Missing or failed
readings report unavailable independently; the test device reports both
unavailable. Motion and ambient light sensors are initialized and logged, but
their readings do not yet drive patterns or automatic brightness.

Sensor drivers use Adafruit MAX1704X, INA237/INA238, LSM6DS, and MAX44009
libraries, with versions pinned in `firmware/platformio.ini`. A small MAX17048
adapter supports the LTC4316-translated address (0x56) without resetting the
fuel gauges. The INA237 adapter uses Adafruit BusIO's checked read so I²C errors
hold the limiter state rather than becoming a false current measurement.

The main controller uses two INA237 sensors (both at native I²C address 0x40; the second is behind
the LTC4316 and appears at 0x20 with the configured XOR mask 0x60) to measure
battery discharge current before the charger/booster-input junction. IN+ faces
the battery; IN- faces the junction. Measurements include booster losses and
controller consumption. Negative charging readings count as zero discharge;
charging magnitude is not reported through BLE.
Each battery has a 3 A normal ceiling and a time-weighted five-minute discharge
average. At 2.5 A average its ceiling ramps down at 0.1 A/s to 1.8 A; below
2.3 A it recovers at 0.05 A/s. Both wings use the lower candidate brightness
scale to stay matched. These thresholds now apply to battery-side amps.
The app preserves requested brightness and displays battery ceilings, discharge
averages, and effective brightness while limiting. The test hardware has no
brightness limiting. Sensors use the Adafruit boards' 15 milliohm shunts and
high measurement range. Missing sensors at boot are logged and disable
feedback; a failed runtime read holds the last limiting state without recovery.
Physical current response and sensor polarity need bench validation.

The physical controller renders RGBW output through nonblocking RMT DMA. The
Hoysund test device renders identical logical frames into two 246-pixel TFT
strips (each LED is 1 x 8 screen pixels). Both target 60 Hz and keep running when
BLE disconnects. Actual frame timing and physical feather mapping need hardware
verification. Wave/Fire currently assume index 0 is the upper root, halfway is the tip, and the end is the lower root.

The shared protocol is version 5, with a compact binary pattern catalog, device
info reporting the LED count, and a 27-byte State carrying current telemetry.
Update the iPhone and both boards together; earlier protocol peers are
incompatible. Pairing and bonding are not required or configured yet.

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
├── graphics/                Wing outline and design assets
├── test_module/             Hoysund display, shared renderer and BLE
├── macos/                   RGBWings-Sim native macOS pattern simulator
├── ios/
│   ├── RGBWingsApp/         SwiftUI app sources and assets
│   └── RGBWingsApp.xcodeproj/
└── protocol/
    ├── BLEProtocol.md      Version 5 BLE GATT and message contract
    └── commands.json       Machine-readable protocol constants and commands
```

## Hardware

- Adafruit QT Py ESP32-S3 with 4 MB flash and 2 MB PSRAM.
- Two SK6812 RGBW strips at 144 LEDs/m; currently configured for 246 LEDs
  per wing (about 1.71 m of strip).
- Two 3.7 V, 6600 mAh batteries, each with a Pololu U3V70F5 5 V regulator.
- Two MAX17048 fuel gauges and two INA237 current sensors; one wing
  branch uses an LTC4316 I2C address translator with XOR mask 0x60.
- LSM6DSOX accelerometer/gyro and MAX44009 ambient light sensor.
- NeoPixel Driver BFF boards for LED data level shifting.

Opposite physical LED installation directions give both wings matching logical
indices. Physical regulator-enable switches control power independently of
firmware. The wings are not intended to operate while charging.

With the regulator-enable switches off, connecting the chargers supplies no
power to the main circuit.

See [AGENTS.md](AGENTS.md) for the full architecture. Pin assignments live in
[hardware-defs.h](firmware/src/hardware-defs.h) and require approval to change.
Configured I2C addresses are 0x36/0x56 for MAX17048, 0x40/0x20 for INA237,
0x6A for LSM6DSOX, and 0x4A for MAX44009. Verify wiring against the constants
in `hardware-defs.h`.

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

## Test hardware and BLE discovery

For development on the Hoysund 2.8-inch ESP32-S3 display module, use the separate
[test_module project](test_module/README.md). It compiles the same BLE source as
the wing firmware and displays live connection status.

After uploading the firmware, use nRF Connect on a physical iPhone:

1. Power or reset the ESP32-S3. No serial monitor connection is required.
2. Scan for `RGBWings`. Its advertising data should include service UUID
   `9c7a0000-6e89-4b4a-a2c4-3f9049e62410`; the name is in the scan response.
3. Connect and discover services. Confirm that UUID is present as a primary
   service. Discover Command (write), Result (read/indicate), State (read/notify),
   Batteries (read/notify), Pattern catalog (read), and Device info (read).
   Read the initial values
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

## macOS simulator

Open `macos/RGBWings-Sim.xcodeproj` and run the `RGBWings-Sim` scheme on macOS 27
or newer. The single-window app previews all 39 patterns using the actual C++
firmware engine, with a pattern popup, arrow-key navigation, brightness,
per-pattern speed, and light falloff controls. It shows two mirrored wing shapes
with inward-facing, additive LED illumination behind the black wing artwork.
Starts at 100% brightness, selecting Rainbow on first launch and restoring the
last selected pattern on subsequent launches. Optical spread and the estimated feather
positions are approximations. See [simulator setup and checks](macos/README.md).

## Shared protocol and development

Read [BLEProtocol.md](protocol/BLEProtocol.md) alongside
[commands.json](protocol/commands.json) before implementing BLE on either
platform. Update both files and both implementations together when changing
commands. Build both projects after cross-platform code changes.

Keep animation rendering nonblocking, preserve RGBW and fractional/subpixel
drawing, and poll batteries independently of animation rendering. Animations
must continue when the iPhone disconnects. Keep mirroring and independent wing rendering controlled by pattern properties.

## RGBW drawing and output

`firmware/src/RGBW_LED.h` declares all color and drawing methods. `RGBWPixel`
contains RGBW application channels and a `direct` flag; `HardwarePixel` contains
four bytes in SK6812 GRBW wire order. `RGBWPixel::fromHSV`, `corrected`, `mixed`,
and `toHardware` replace the old standalone color helpers. A `GammaTable`
applies gamma 2.4 and brightness to all four channels. As in the original code,
`direct=true` bypasses both gamma and brightness.

Each `RGBWCanvas` uses caller-owned pixel storage and has its own brightness.
Pixel access uses signed pointer-sized indexes, preserving negative-index
clipping without narrowing 64-bit indexes in the macOS simulator.
It supports fills, opacity, fractional-width dots, rainbow drawing, and sparkles.
Dot coordinates use pixel intervals `[i, i+1)`; ranges are clipped with exclusive
end indices. `rainbowColor` remains available. The pattern engine builds on these primitives for shared or independent wing output.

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
transfer (about 63 KB for two 246-pixel strips, plus the 4 KB DMA buffer).
Hardware pins and the current 246-pixel count remain in `hardware-defs.h`.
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

Particles motion and collision checks (including strip wraparound and flash fading):

```sh
c++ -std=c++17 -Wall -Wextra -fsanitize=address,undefined \
  -I firmware/src firmware/src/RGBW_LED.cpp \
  firmware/test/graphics/test_particles.cpp -o /tmp/rgbw-particles-test
/tmp/rgbw-particles-test
```

Bay Bridge (ID 34) maps slowly evolving, single-octave 3D Perlin noise across both wings using the estimated X/Y feather coordinates and measured segment lengths. Grayscale uses the W channel; speed controls time evolution.

Pacifica (ID 35), TwinkleFox (ID 36), and Lines (ID 37) adapt the supplied FastLED effects to RGBW, with neutral white extracted to W. All support speed control. Pacifica is mirrored; the other two run independently per wing. Both boards share these renderers, and iOS discovers them through the existing BLE catalog. FastLED attribution and the MIT license are in `firmware/licenses/FastLED.txt`.

FlowField (ID 38) adapts the FastLED example with a moving rainbow Lissajous line, noise-driven color advection and fading trails on a shared 32×24 grid sampled at both wings’ X/Y coordinates. Supports speed control; not mirrored.
