# RGBW Wings

Two detachable, 3D-printed wings with addressable RGBW LEDs, controlled by an
ESP32-S3 and a SwiftUI iPhone app. The controller generates animations locally;
the app selects patterns, adjusts brightness and speed, and displays both
battery charge levels over Bluetooth Low Energy (BLE).

## Current status

Both firmware targets share the pattern renderer, BLE command handler, and
37-pattern catalog. Wobble is the first-boot default, with speed at 100% and
independent 5–7.5 simulation-second oscillation periods on each wing.
The main controller starts at brightness 64/255 (about 25%); the test display
starts at 255/255 (100%). The selected pattern survives reboot. After a panic,
watchdog reset, or CPU lockup, the firmware starts in Off and saves Off as
the boot pattern until a new pattern is selected. Brightness and speed reset on reboot.
Brightness is global; the app remembers speed per controller and pattern.
Mirroring is defined by each pattern. Only Align, Color, and Off hide the speed slider.
Pattern changes fade the outgoing animation down over 0.3 seconds, then start
the new animation and fade it up over 0.3 seconds, independently of speed.
The same transition runs on both firmware targets and the Mac simulator.

The catalog is alphabetical, followed by Align, Feather Test, and Off:
Bay Bridge, Boing, Breathe, Campfire, Color, Color Tide, Comet, Embers, Feather
Chase, Feather Fan, Fire, Flash, FlowField, Footfall Ripples, Heartbeat,
Lightning, Lines, Liquid Light, Motion, Northern Lights, Pacifica, Panorama
Wave, Pendulum, Pendulum Kick, Rain, Rainbow, Sparkles, Twinkle Constellation,
TwinkleFox, Wake, Wave, Wingtip Trails, Wobble, Zig Zag, Align, Feather Test,
and Off.
Breathe fades the selected color from fully dark to full brightness and back
over five simulation seconds. Patterns with color selection remember their
colors across controller restarts. Twinkle Constellation defaults to W-channel
white, and Wave defaults to blue.
Align colors individual physical segments, and Feather Test lights successive
lower feather edges using the installed pixel boundaries.


Adjust is a separate mapping override, with a White/Red/Green/Blue selector and
hold-to-repeat pixel controls. Both boards report 147 LEDs per strip, so valid
indices are 0–146. Done restores the selected pattern. On disconnect the app scans again, connects to the first available controller,
and reads its current settings.

The main controller samples both MAX17048 fuel gauges once per second and
reports their charge percentages through BLE and Serial. Missing or failed
readings report unavailable independently; the test device reports both
unavailable. Motion and ambient light sensors are initialized and logged, but
their readings do not yet drive patterns or automatic brightness.

Sensor drivers use Adafruit MAX1704X, INA237/INA238, LSM6DS, and MAX44009
libraries, with versions pinned in `firmware/platformio.ini`. A small MAX17048
adapter supports the LTC4316-translated address (0x46) without resetting the
fuel gauges. The INA237 adapter uses Adafruit BusIO's checked read so I²C errors
hold the limiter state rather than becoming a false current measurement.

The main controller uses two INA237 sensors (both at native I²C address 0x40; the second is behind
the LTC4316 and appears at 0x30 with the configured XOR mask 0x70) to measure
battery discharge current before the charger/booster-input junction. IN+ faces
the battery; IN- faces the junction. Measurements include booster losses and
controller consumption. Negative readings count as zero discharge for limiting. BLE reports the signed
current, including charging current.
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

The physical controller sends both strips concurrently using RMT, with DMA on
the left and interrupts on the right. The Hoysund TFT shows the same 147-pixel
frames in a wing preview or as two rows in its regular display mode. Both
controllers target 60 Hz and keep running after BLE disconnects. The tip
boundary is at index 68. Actual frame timing and physical mapping still need
hardware verification.

The shared protocol is version 5, with a compact binary pattern catalog, device
info reporting the LED count, and a 29-byte State carrying pattern color and current telemetry.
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

- Adafruit QT Py ESP32-S3 with 8 MB flash and no PSRAM ([Adafruit 5426](https://www.adafruit.com/product/5426)).
- Two SK6812 RGBW strips at 144 LEDs/m; currently configured for 147 LEDs
  per wing (about 1.71 m of strip).
- Two 3.7 V, 6600 mAh batteries, each with a Pololu U3V70F5 5 V regulator.
- Two 1N4001 diodes on a small breadboard combine the regulator outputs
  to supply the QT Py through its 5V pin.
- Two MAX17048 fuel gauges and two INA237 current sensors; one wing
  branch uses an LTC4316 I2C address translator with XOR mask 0x70.
- LSM6DSOX accelerometer/gyro and MAX44009 ambient light sensor.
- NeoPixel Driver BFF boards for LED data level shifting.

Opposite physical LED installation directions give both wings matching logical
indices. Physical regulator-enable switches control power independently of
firmware. The wings are not intended to operate while charging.

Each diode's anode (unbanded end) connects to its own regulator's 5V output.
Both cathodes (banded ends) join at the QT Py's 5V pin, allowing either regulator
to power the controller while blocking supply backfeed into disabled regulator
rails. Each LED strip receives power directly from its own regulator output.
All grounds are common.

With the regulator-enable switches off, connecting the chargers supplies no
power to the main circuit.

See [AGENTS.md](AGENTS.md) for the full architecture. Pin assignments live in
[hardware-defs.h](firmware/src/hardware-defs.h) and require approval to change.
Configured I2C addresses are 0x36/0x46 for MAX17048, 0x40/0x30 for INA237,
0x6A for LSM6DSOX, and 0x4A for MAX44009. Verify wiring against the constants
in `hardware-defs.h`. The sensor hub connects to the QT Py's onboard STEMMA QT
socket (`Wire1`, SDA GPIO 41 and SCL GPIO 40).

## Build the firmware

Install PlatformIO Core, or the PlatformIO extension for VS Code. Run these
commands from the project root:

```sh
pio run --project-dir firmware
pio run --project-dir firmware --target upload
pio device monitor --project-dir firmware
```

The configured environment is `adafruit_qtpy_esp32s3_nopsram`, pinned to pioarduino
55.03.35 (Arduino 3.3.5) for the IDF 5 RMT DMA and transmit APIs. Uploading requires the board to be connected over USB. Serial
monitor runs at 115200 baud, matching the firmware.

On boot, the QT Py's onboard NeoPixel flashes red ten times (35 ms on and
35 ms off), then glows blue during initialization for at least 150 ms. It
turns steady green when wing LED output and BLE advertising are ready.
If either fails to initialize, it stays blue and Serial reports the error.
Sensor availability is reported separately over Serial.

## Validate the assembled wings

The `hardware_validation` environment uses the same QT Py, pin assignments,
BLE controls, and current limiter as the normal build. It clears both strips
at startup and starts in Off at 25% requested brightness.

```sh
pio run -d firmware -e hardware_validation
pio run -d firmware -e hardware_validation -t upload
pio device monitor -d firmware -e hardware_validation
```

1. Connect USB to the QT Py for upload and serial monitoring. Leave the battery
   chargers disconnected during operation. Open the monitor at 115200 baud and
   reset the QT Py with both wing supplies enabled to capture the startup report.
2. Check the I²C scan and initialization messages. Expect `0x30` and `0x40`
   for the INA237s, `0x36` and `0x46` for the MAX17048s, `0x6A` for the
   LSM6DSOX, and `0x4A` for the MAX44009. The scan prints the STEMMA QT
   bus pins (SDA GPIO 41 and SCL GPIO 40).
3. Check that both battery percentages and both current readings are available
   before raising brightness. Tilt and rotate the assembly to see the
   accelerometer and gyro respond, then cover and uncover the light sensor to
   check the lux reading.
4. Connect to **RGBWings** from the iPhone app. Open **Adjust** and check white,
   red, green, and blue at index 0 on both wings. Step through the tip and
   verify that index 146 lights the final LED on each wing. Use **Align** to
   check the strip orientation and feather boundaries.
5. Select a mirrored pattern and then an independent pattern such as Wobble.
   Confirm both wings animate and continue after disconnecting the iPhone.
   Watch the one-second Serial status for frame counts, draw and transmit
   times, battery current, and limiting. Both 147-pixel strips transmit
   concurrently, with about 5.75 ms on the wire per strip including latch time.

Select `adafruit_qtpy_esp32s3_nopsram` when uploading the normal startup build.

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
or newer. The single-window app previews all 37 patterns using the actual C++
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

`RGBW_RMT.h` declares the output interface. `RGBWRMT::begin` allocates two
RMT transmit channels, DMA for the left and interrupt-driven for the right.
`show(leftWing, rightWing)` encodes both canvases and starts concurrent output.
`show(leftWing, nullptr)` reuses the left encoded buffer for both transfers.
Call `poll()` regularly to check completion on both channels.
Submit another frame only when
`busy()` is false. Both strips must match the configured pixel count. Check all
returned error codes. Use these methods from one task. `end()` waits for an
in-flight transfer and is intended only for teardown, outside the animation loop.

The driver sends GRBW, most-significant bit first, with a 100 microsecond latch
interval. It keeps immutable pre-encoded symbols in internal RAM during each
transfer (about 38 KB for two 147-pixel strips, plus the 4 KB DMA buffer).
The pins are in `hardware-defs.h`. The count and edge boundaries are in `WingStripConfig.h`.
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

Bay Bridge (ID 34) maps slowly evolving, single-octave 3D Perlin noise across both wings using the estimated X/Y feather coordinates and installed pixel boundaries. Grayscale uses the W channel; speed controls time evolution.

Pacifica (ID 35), TwinkleFox (ID 36), and Lines (ID 37) adapt the supplied FastLED effects to RGBW, with neutral white extracted to W. All support speed control. Pacifica is mirrored; the other two run independently per wing. Both boards share these renderers, and iOS discovers them through the existing BLE catalog. FastLED attribution and the MIT license are in `firmware/licenses/FastLED.txt`.

FlowField (ID 38) adapts the FastLED example with a moving rainbow Lissajous line, noise-driven color advection and fading trails on a shared 32×24 grid sampled at both wings’ X/Y coordinates. Supports speed control; not mirrored.


Pattern transition checks (real-time timing, rapid selection, Adjust, direct-output
motion highlights, Flash startup, autonomous cycling, and clock rollover):

```sh
clang++ -std=c++17 -fsanitize=address,undefined -g -I firmware/src \
  firmware/test/graphics/test_pattern_transitions.cpp firmware/src/Patterns.cpp \
  firmware/src/RGBW_LED.cpp -o /tmp/RGBWings-test-transitions
/tmp/RGBWings-test-transitions
```

The Hoysund test device supports an external Adafruit LSM9DS1 accel/gyro on its
shared I2C port (SDA GPIO 16, SCL GPIO 15), using the production motion filter.
Boot diagnoses reversed signal wiring; unavailable motion falls back to neutral.
See [test-device motion setup](test_module/README.md#lsm9ds1-motion-input).
