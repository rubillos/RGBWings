# RGBWings

![Illuminated RGBWings with red tips fading to gold and white along the feathered edges](graphics/rgbwings.webp)

RGBWings is a pair of wearable, 3D-printed wings with **294 individually
addressable RGBW LEDs**. An ESP32-S3 animates both wings at a target of
60 frames per second. An iPhone controls the light show over Bluetooth Low
Energy (BLE). Put the phone away and the animations keep running.

The same C++ renderer drives the wearable, a touchscreen test board, and a
Mac simulator. Of the [37 patterns](#pattern-catalog), seven respond to
movement. Lean to pool light on one side, turn to fan out the feathers,
or take a step to send ripples up both wings.

## Quick start

| Goal | Start here |
| --- | --- |
| Preview the wings without hardware | Open [RGBWings-Sim](macos/RGBWings-Sim.xcodeproj) in Xcode on macOS 27 or later and run the `RGBWings-Sim` scheme. |
| Test the assembled wings | Install PlatformIO and use the [validation build](#validate-the-assembled-wings). It starts with both strips off. |
| Run the wearable | [Build and upload the firmware](#build-the-firmware) to the Adafruit QT Py ESP32-S3. |
| Control a board from an iPhone | [Build the iPhone app](#build-the-iphone-app) for iOS 27 or later. Allow Bluetooth access when prompted. |
| Test BLE without LED strips | Set up the [Hoysund touchscreen module](test_module/README.md) with its two vendor libraries. |

For a first look on the Mac, use the arrow keys to switch from **Rainbow**
to **Footfall Ripples** and click **Stomp**. Then select **Liquid Light**,
move **Lean**, and click **Center** to watch the color settle.

## Using the iPhone app

The app connects to the first available RGBWings controller. If both boards
are nearby, power on just the one you want to control. After a disconnect,
the app scans again and reads the controller's current settings.

- **Tap a name** to start a pattern. Brightness applies globally. The app
  remembers speed (10–200%) separately for each pattern and controller.
- **Color Selection** offers a spectrum slider and independent red, green,
  blue and white switches. The controller saves each pattern's color.
- **Check the boxes** beside patterns, then tap **Cycle Selected** below
  Off. Set **Cycle Time** to 30–180 seconds per pattern. The controller
  repeats the marked patterns in list order even if the app closes. Changing
  brightness, speed, color or cycling settings gives the current pattern at
  least ten more seconds. Tap a name, clear all marks or enter Adjust to stop.
- **Tap either battery** for both charge levels, voltages, signed currents,
  estimated runtime and current limits. The brightness slider keeps its
  requested value when the controller reduces output.
- **Adjust** lights one pixel on each wing in white, red, green or blue.
  Hold + or − to move through indices 0–146. Tap **Done** to resume the
  selected pattern. Adjust bypasses requested brightness and still obeys
  current limiting.

### Startup and transitions

On first boot, both boards run **Wobble** at 100% speed. The wearable starts
at 64/255 brightness (about 25%) and the test display at 255/255. A normal
restart restores the last manually selected pattern and saved colors. Cycling
stops on reboot, but the phone remembers the marks and interval. After a
panic, watchdog reset or CPU lockup, the controller saves **Off** and stays
there until you select another pattern. The validation build always starts
in Off.

On both boards and the Mac, switching patterns fades the old effect to black
over 0.3 seconds, then fades the new one in over 0.3 seconds. Speed does not
affect the fade. Selecting the same pattern again or entering or leaving
Adjust takes effect immediately.

## Pattern catalog

The app combines the 30 base patterns and seven **motion** patterns from the
[firmware catalogs](firmware/src/Patterns.cpp). The **Color** column gives
the default when a pattern supports color selection. White uses the dedicated
W channel. **Mirrored** means matching logical pixels on both wings. Each
pattern determines this behavior. All patterns except Color, Align and Off
support speed control. Times below assume 100% speed.

| ID | Pattern | Effect | Mirrored | Color |
| ---: | --- | --- | :---: | --- |
| 34 | Bay Bridge | A slowly evolving noise field drifts across the wings. | No | White |
| 33 | Boing | A bar compresses and rebounds at each end of the strip. | No | White |
| 4 | Breathe | Light fades from dark to full and back in five seconds. | Yes | Green |
| 11 | Campfire | Four independent fires flicker from the roots toward the tips. | No | — |
| 47 | Color | Both wings hold one steady color. | Yes | White |
| 22 | Color Tide | A horizontal tide rises and recedes into the next hue. | Yes | — |
| 15 | Comet | A blue-white core circles the strip with a long, tapered tail. | Yes | — |
| 17 | Embers | Orange sparks rise and fade. | No | — |
| 13 | Feather Chase | Overlapping fades trace the upper edge, then each feather. | Yes | — |
| 43 | Feather Fan | **Motion** · Turning opens a fan on the opposite wing. | No | — |
| 6 | Fire | Red flames climb both edges with orange, yellow and white highlights. | No | — |
| 8 | Flash | Bright pulses race from the tips down both edges. | Yes | White |
| 38 | FlowField | A moving rainbow curve leaves trails that drift across both wings. | No | — |
| 41 | Footfall Ripples | **Motion** · Steps send ripples outward from both roots. | Yes | — |
| 16 | Heartbeat | Paired pulses travel toward the tips. | Yes | Red |
| 20 | Lightning | A blue-white strike shoots down one edge and leaves a red afterglow. | No | — |
| 37 | Lines | Colored particles wrap around each strip and trail off. | No | — |
| 42 | Liquid Light | **Motion** · Color pools on the lowered side and sloshes as you lean. | No | — |
| 46 | Motion | **Motion** · Lean, twist and vertical movement add highlights to inward ripples. | No | — |
| 25 | Northern Lights | Green and blue curtains drift across the full span. | No | — |
| 35 | Pacifica | Four layers of ocean waves form bright whitecaps. | Yes | — |
| 23 | Panorama Wave | A broad blue band sweeps across both wings. | No | — |
| 27 | Pendulum | A swinging glow cycles through colors and white. | No | — |
| 45 | Pendulum Kick | **Motion** · Rocking sets a colored glow swinging. | No | — |
| 18 | Rain | Droplets fall with trailing streaks. | No | Blue |
| 1 | Rainbow | A continuous spectrum circles each strip every three seconds. | Yes | — |
| 7 | Sparkles | Soft spots flash and fade independently. | No | White |
| 21 | Twinkle Constellation | Fixed stars pulse at different rates. | No | White |
| 36 | TwinkleFox | Twinkles warm as they fade through changing holiday palettes. | No | — |
| 44 | Wake | **Motion** · Movement stirs ribbons that settle into dim stars. | No | — |
| 5 | Wave | A wave of light travels from top to bottom. | Yes | Blue |
| 40 | Wingtip Trails | **Motion** · Turning sends a comet up the opposite wing. | No | — |
| 32 | Wobble | Twelve bands oscillate independently on each wing with periods of 5–7.5 seconds. | No | White |
| 9 | Zig Zag | A fast dot reverses direction before leaving the strip. | No | — |
| 30 | Align | A white upper edge and distinct feather colors mark strip boundaries. | Yes | — |
| 12 | Feather Test | One lower feather lights in white at a time, from tip to root. | Yes | — |
| 0 | Off | All wing LEDs go dark. | Yes | — |

Campfire adapts Mark Kriegsman's Fire2012. Pacifica, TwinkleFox, Lines and
FlowField also adapt FastLED effects. See the [FastLED license](firmware/licenses/FastLED.txt).

## Hardware

Each detachable wing has a black PETG frame, a translucent diffuser and a
gold strip cover. The LEDs shine inward through the [wing artwork](graphics/wing-outline.png).
The center brace holds the controller, batteries, chargers and regulators.
See [AGENTS.md](AGENTS.md) for the parts list, print settings and geometry.

| Component | Configuration |
| --- | --- |
| Controller | [Adafruit QT Py ESP32-S3](https://www.adafruit.com/product/5426) with 8 MB flash and no PSRAM |
| Lighting | Two SK6812 RGBW strips, each with 147 LEDs at 144 LEDs/m (about 1.02 m per wing), and two NeoPixel Driver BFF level shifters |
| Power | Two 3.7 V, 6600 mAh packs, each with a USB-C charger and a Pololu U3V70F5 5 V regulator |
| Battery monitoring | Two MAX17048 fuel gauges and two INA237 current sensors, with an LTC4316 address translator on one branch |
| Motion and light | An LSM6DSOX accelerometer/gyroscope drives motion effects. The validation build reports MAX44009 lux readings. Automatic brightness is pending. |

### LED layout

The left strip runs clockwise and the right counterclockwise. Both start at
the root, run along the smooth upper edge (0–67), then return along ten
lit feather edges (68–146). This gives corresponding pixels the same index
on both wings. The firmware, simulator and test board share the offsets and
estimated coordinates in [WingStripConfig.h](firmware/src/WingStripConfig.h).

### Power and sensors

Each regulator powers its own LED strip. A 1N4001 diode connects each 5 V
output to the QT Py supply. Each anode faces its regulator, and the banded
cathodes meet at the QT Py 5V pin. All grounds are common. The physical
switch controls the regulator enable inputs. **Keep the wing supplies off
while charging the battery packs.**

[hardware-defs.h](firmware/src/hardware-defs.h) maps the LED outputs and the
STEMMA QT bus (`Wire1`, SDA GPIO 41, SCL GPIO 40). The LTC4316 applies XOR
mask `0x70` to one pair of sensors. The expected addresses are listed in
the [validation procedure](#validate-the-assembled-wings).

Each INA237 measures battery current through a 15 mΩ shunt. IN+ faces the
battery and IN− faces the charger and booster junction. This includes
regulator losses and the controller load. Positive current means discharge,
negative means charging. The firmware reports both packs once per second.
[Estimated runtime](firmware/src/BatteryRuntime.h) uses each pack's remaining
charge and its average discharge current over the last 15 seconds. The app
shows the shorter estimate when both are available.

The [current limiter](firmware/src/CurrentLimiter.h) tracks a separate
five-minute average for each battery. At 2.5 A average, that battery's
ceiling drops from 3 A toward 1.8 A at 0.1 A/s. Below 2.3 A it recovers at
0.05 A/s. Both wings use the lower of the two brightness scales so they stay
matched. If either current sensor is missing at startup, feedback is unavailable.
An invalid read during operation holds the previous scale. Verify polarity,
current response, frame timing and physical alignment on the assembled wings.

## Build the firmware

Install PlatformIO Core, or the PlatformIO extension for VS Code. Run these
commands from the project root.

```sh
pio run --project-dir firmware
pio run --project-dir firmware --target upload
pio device monitor --project-dir firmware
```

The default environment is `adafruit_qtpy_esp32s3_nopsram`. The
[PlatformIO configuration](firmware/platformio.ini) pins pioarduino
55.03.35 (Arduino 3.3.5), NimBLE-Arduino and the Adafruit sensor libraries.
Connect the board over USB to upload. The serial monitor runs at 115200 baud.

On boot, the QT Py's onboard NeoPixel flashes red ten times (35 ms on and
35 ms off), then glows blue during initialization for at least 150 ms. It
turns steady green when wing LED output and BLE advertising are ready.
If either fails to initialize, it stays blue and Serial reports the error.
Serial reports sensor availability separately. An orange flash marks an incoming
BLE command. A cyan flash marks the start of a new animation cycle for patterns
with a defined cycle. Both flashes last 100 ms and orange takes priority.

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
[test module](test_module/README.md). Install the vendor's TFT_eSPI 2.5.43 and
FT6336-arduino libraries as described there before building. The screen draws
the same frames as the wearable. An optional [external LSM9DS1](test_module/README.md#lsm9ds1-motion-input)
provides motion input on SDA GPIO 16 and SCL GPIO 15. Without it, motion
input stays neutral. This board has no battery telemetry or current limiting.

Both firmware targets use **BLE protocol v5**. State is 38 bytes and includes
cycling and current limits. Batteries is 13 bytes and includes runtime. Pairing
and bonding are pending. To check either board with nRF Connect, close the
control app first so it won't reconnect automatically.

1. Power or reset the ESP32-S3. No serial monitor connection is required.
2. Scan for `RGBWings`. Its advertising data should include service UUID
   `9c7a0000-6e89-4b4a-a2c4-3f9049e62410`. The scan response contains the name.
3. Connect and discover services. Confirm that UUID is present as a primary
   service. Discover Command (write), Result (read/indicate), State (read/notify),
   Batteries (read/notify), Pattern catalog (read), Motion pattern catalog
   (read) and Device info (read). Compare the initial values with the
   [protocol reference](protocol/BLEProtocol.md).
4. Disconnect and scan again. The device should advertise again.

Serial output reports advertising startup or initialization failure. BLE starts
independently of LED initialization, so an LED error does not prevent discovery.

## Build the iPhone app

<img align="right" width="128" alt="RGBWings app icon" src="ios/RGBWingsApp/Assets.xcassets/AppIcon.appiconset/AppIcon.png">

Open `ios/RGBWingsApp.xcodeproj` in Xcode and select the `RGBWingsApp` scheme.
Choose a simulator for UI development or a physical iPhone for BLE integration.
Configure a development team and a unique bundle identifier for device builds.

The deployment target is **iOS 27.0**. To check compilation without signing,
run this command from the project root.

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
The simulator starts at 100% brightness and restores the last pattern after
the first launch. Lean, Twist, Step and Stomp simulate movement. The light
spread and feather positions are approximations. The simulator omits BLE,
battery monitoring and current limiting. See [simulator setup and checks](macos/README.md).

## Shared protocol and development

Read [BLEProtocol.md](protocol/BLEProtocol.md) alongside
[commands.json](protocol/commands.json) before implementing BLE on either
platform. Update both files and both implementations together when changing
commands. Build both firmware targets and the app after cross-platform changes.

Keep animation rendering nonblocking, preserve RGBW and fractional/subpixel
drawing, and poll batteries independently of animation rendering. Animations
must continue when the iPhone disconnects. Define mirroring in each pattern.

## RGBW drawing and output

[RGBW_LED.h](firmware/src/RGBW_LED.h) defines the drawing interface.
`RGBWPixel` holds four application channels and a `direct` flag. `HardwarePixel`
holds four bytes in SK6812 GRBW wire order. A `GammaTable` applies gamma 2.4
and brightness to all four channels. Direct pixels bypass both, while pattern
transitions and current limiting still apply.

Each `RGBWCanvas` uses caller-owned pixel storage and has its own brightness.
Pixel access uses signed pointer-sized indexes, preserving negative-index
clipping without narrowing 64-bit indexes in the macOS simulator.
It supports fills, opacity, fractional-width dots, rainbow drawing, and sparkles.
Dot coordinates use pixel intervals `[i, i+1)`. Ranges are clipped with exclusive
end indices. The pattern engine uses these primitives for mirrored or
independent wing output.

[RGBW_RMT.h](firmware/src/RGBW_RMT.h) declares the output interface.
`RGBWRMT::begin` allocates two RMT transmit channels. The left channel
uses DMA and the right uses interrupts.
`show(leftWing, rightWing)` encodes both canvases and starts concurrent output.
`show(leftWing, nullptr)` reuses the left encoded buffer for both transfers.
Call `poll()` regularly to check completion on both channels. Submit another
frame only when `busy()` is false. Both strips must match the configured
pixel count. Check all returned error codes. Use these methods from one task. `end()` waits for an
in-flight transfer and is intended only for teardown, outside the animation loop.

The driver sends GRBW, most-significant bit first, with a 100 microsecond latch
interval. It keeps immutable pre-encoded symbols in internal RAM during each
transfer (about 38 KB for two 147-pixel strips, plus the 4 KB DMA buffer).
The pins are in `hardware-defs.h`. The count and edge boundaries are in `WingStripConfig.h`.
Electrical timing and strip output still need verification on the actual hardware.
The DMA API is documented in the [Espressif RMT guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/rmt.html).

The following example draws a red dot and a rainbow after initialization, when the driver is idle.

```cpp
leftWing.clear();
leftWing.setDot(colorRed, 12.5f, 2.0f);
rightWing.drawRainbow(0.0f, 0, num_leds_per_strip);
esp_err_t result = strips.show(leftWing, rightWing);
```

## Tests without hardware

Run the graphics tests from the repository root with a C++17 compiler.

```sh
c++ -std=c++17 -Wall -Wextra -fsanitize=address,undefined \
  -I firmware/src firmware/src/RGBW_LED.cpp \
  firmware/test/graphics/test_graphics.cpp -o /tmp/rgbw-graphics-test
/tmp/rgbw-graphics-test
```

The transition tests cover real-time fades, rapid selections, Adjust,
motion highlights, Flash startup, autonomous cycling and clock rollover.

```sh
clang++ -std=c++17 -fsanitize=address,undefined -g -I firmware/src \
  firmware/test/graphics/test_pattern_transitions.cpp firmware/src/Patterns.cpp \
  firmware/src/RGBW_LED.cpp -o /tmp/RGBWings-test-transitions
/tmp/RGBWings-test-transitions
```

The [Mac bridge tests](macos/README.md) exercise every pattern. The
[iOS checks](ios/README.md#validation) test BLE decoding and cycle commands.
