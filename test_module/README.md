# Hoysund 2.8-inch BLE development module

PlatformIO project for the Hoysund ES3C28P or ES3N28P ESP32-S3 display module.

## Build and upload

Copy the board vendor's TFT_eSPI 2.5.43 and FT6336-arduino library folders
into `test_module/lib/TFT_eSPI` and `test_module/lib/FT6336-arduino`, respectively.
Use the module-specific TFT_eSPI release so its display initialization matches the board.

From the repository root:

```sh
pio run --project-dir test_module
pio run --project-dir test_module --target upload
pio device monitor --project-dir test_module
```

Connect the module's USB-C port with a data cable. If automatic upload fails,
hold BOOT, press and release RESET, then release BOOT and retry. Press RESET
after uploading if the board remains in download mode. If multiple boards are
attached, specify `--upload-port` for upload and `--port` for the monitor.
Serial uses native USB CDC at 115200; startup never waits for the monitor.
Every second, Serial reports the rendered frame count, elapsed reporting interval
in milliseconds, and latest pattern draw duration in microseconds (`draw=...us`).
Draw timing covers the shared `Wings::frame` renderer for both wings, excluding
TFT transfers and display updates.

## Shared patterns and BLE

This project compiles the same `WingsBLE`, `WingsController`, `Patterns`,
`WingsState`, and `RGBW_LED` code as the main firmware, using thin source wrappers.
There is no separate test settings model. Both boards use protocol version 5;
update the iPhone app at the same time. See `../protocol/BLEProtocol.md`.

The test device saves the last selected normal pattern in nonvolatile storage,
whether selected through touch controls or BLE, and restores it after restart.
With no saved selection it starts with Wobble. After a crash reset it starts in
Off and keeps Off as the boot pattern until a new selection. Adjust mode is not restored.

The catalog is generated from polymorphic pattern structs.
Rainbow/Wave mirror their pixels, Fire/Sparkles/Zig Zag/Campfire vary per wing, and all solid
patterns mirror. Align, Color, and Off have no speed control. Breathe uses the selected color and adjustable speed. Mirroring is not user
selectable. Brightness affects all RGBW channels; speed ranges from 10–200%.

The temporary wing preview shows the pattern name at the top and both wing
outlines in a 320 x 183 pixel area at the bottom (y=57), inset 3 pixels
from the drawing area edges. The RGBWings title,
and brightness/speed displays are hidden. The connection dot is in the upper-right
corner. Prev, a play/pause symbol,
and Next touch buttons sit in a compact centered row below the pattern name,
with #606060 backgrounds, white outlines, 57-pixel width, 39-pixel height,
and labels/symbols reduced by 20%, overlapping
the wing area. The center button shows pause bars while running and a play
triangle while paused; pressed buttons have cyan backgrounds with black labels/symbols. The
pattern name starts 6 pixels below the top; buttons start at y=39. Button labels are shifted down
2 pixels. Touch targets extend 20 pixels above and below each button, plus
20 pixels left of Prev and right of Next. A static dark gray (RGB 96/96/96) exterior outline sits
2 pixels outside the LED paths. Tap the lower half of the screen to toggle
the outline; it starts hidden after boot. Set `wingPreview` to false in `src/main.cpp` to
restore the regular display and controls.

LEDs follow the estimated feather vertices, interpolated by the installed
pixel count within each lit edge. The upper edge curves 25 pixels above its
straight chord at the midpoint, and the right-wing outline is mirrored.
Each outline displays the shared renderer output with its gamma and brightness.
The white channel is added to TFT RGB and clamped. LED screen geometry is cached
at startup. The display driver rasterizes the lines once into cached per-pixel LED
ownership, preserving clipping and overlap order. Each frame clears only the LED
spans and writes colors directly into the 16-bit sprite. The gray outline is stored
as a compact list of offsets and changed only when its visibility is toggled; its
full-size startup sprite is then released. Buffered updates transfer only short
horizontal spans covering the LED
paths and optional outline, leaving the black interiors and overlaid controls alone.
The outline spans remain included while hidden so toggling it off clears its pixels.
SPI remains at the vendor's 40 MHz setting; updates target 60 Hz.
Startup logs report cached line/span counts and pixels sent per frame. Once per
second, Serial reports achieved frame count and the latest timings in microseconds:
`draw` (shared pattern renderer), `render` (sprite composition), `display` (SPI
transfer), and `frame` (pattern, status updates, and preview combined, excluding
frame pacing and touch/BLE polling before the frame). Adjacent LEDs can share
screen pixels at this resolution.

The shared renderer caches Rain/Embers edge weights and uses their fixed RGB
hues directly. Embers uses broader points (0.14 height radius), 2.5x intensity
clamped to full brightness, and a slower quadratic fade as each point rises. Twinkle Constellation visits only LEDs within each star's radius,
with reusable brightness storage and unchanged maximum blending. Northern Lights
caches spatial sine/cosine terms and uses angle addition for its inner curtain and
hue oscillations; rounding can differ from the original formula by one channel
level. Motion, colors, seeds, and speed scaling are preserved on both devices.


Commands apply at frame boundaries and produce Result indications and changed
State notifications. Settings and animation survive disconnects. Reboot restores
the saved pattern, with Wobble as the first-boot default, and resets brightness
and speed to 100%. Battery levels and currents report unavailable once per second. Short writes under three bytes are ignored
because NimBLE's write callback cannot return an ATT error.

## Verify

1. Upload, connect with the updated iPhone, and check the saved pattern or first-boot Wobble.
   The updated app must show all 37 patterns. The test board uses the connected LSM9DS1 for motion patterns, or neutral input when unavailable.
2. Select Breathe to check the default green, adjustable speed, and both color selectors. Set distinct colors for Breathe and Rain, then power-cycle the board and verify that both colors were retained. Select Align, Color, and Off to check the hidden speed slider.
3. Select Wave, Fire, Sparkles, Flash, Zig Zag, and Campfire: speed appears. Adjust it and brightness;
   confirm app/display state, speed restoration, and output intensity.
4. Confirm mirrored patterns match and Fire/Sparkles/Zig Zag/Campfire differ between strips.
5. Disconnect: animation continues. Reconnect: current settings are read back.
6. In nRF Connect subscribe to Result/State. Write `05 07 02 00 80`; Result
   should be `05 07 02 00`. Mode command `05 08 04 00 01` returns Unknown command.
7. Check that both batteries show unavailable levels, voltages, and currents. Measure frame timing on hardware
   before claiming a sustained 60 Hz rate.

Run host state/render tests from the repository root:

```sh
clang++ -std=c++17 -fsanitize=address,undefined -g \
  test_module/test/test_state.cpp firmware/src/Patterns.cpp \
  firmware/src/RGBW_LED.cpp -o /tmp/RGBWings-test-state
/tmp/RGBWings-test-state
```

The production hardware pin assignments are unchanged. The test board never
initializes physical wing strip pins.

## Hardware configuration sources

The supplied ES3C28P/ES3N28P specification describes 16 MB QSPI flash, 8 MB OPI
PSRAM, native USB, and a 240 x 320 ILI9341V screen. `platformio.ini` overrides
the generic ESP32-S3 DevKitC board defaults accordingly.

`include/DisplaySetup.h` follows the vendor's Arduino
`Install libraries/TFT_eSPI/User_Setup.h` and `Example_01_Simple_test/spi_dev.h`:

| Display signal | GPIO |
| --- | --- |
| MOSI | 11 |
| MISO | 13 |
| SCLK | 12 |
| CS | 10 |
| DC | 46 |
| Backlight, active high | 45 |
| Reset | Shared hardware reset; no separate GPIO |

The project supplies the display configuration at build time (HSPI, 40 MHz).
The supplied FT6336 library enables capacitive touch with SDA 16, SCL 15,
INT 17, and reset 18, rotated to match the landscape screen. Audio, SD card,
and the onboard RGB LED are unused.

The idle BLE status reads “Ready”. Tap Prev or Next at the upper right to
select the previous or next pattern in alphabetical name order, wrapping at either end. Each
press changes once; release before pressing again. Selection exits Adjust
and updates the connected iPhone through the existing BLE State notification.
Verify both buttons on hardware, including wraparound between Zig Zag and Align. The production wing controller's
hardware pin assignments are unchanged.

## Adjust verification

Open Adjust in the iPhone app. The display must read Adjust and show one white
pixel on each strip at index 0. Hold + to advance, select each color, and check
indices 0 and 143 without wrapping past the boundaries. Brightness 0 must still
allow mapping. Done restores the previous pattern. In nRF Connect,
`05 01 05 00 01 8F 00 01` selects red at index 143;
`05 02 05 00 00 8F 00 01` exits Adjust.

Rainbow now uses an explicit RGBW palette with smooth last-to-first interpolation.

Fire verification: both ends of each visualizer strip should start red, gaining
orange/yellow/white as flame detail rises inward toward the center (four origins
across both wings).
Flash verification: new pulses launch every 0.3–1 second at 100% speed; each traveling pulse retains a full-intensity core until it
leaves the strip; changing global brightness should still scale the pulse.

Zig Zag verification: each wing starts a colored dot in its middle half, reverses
after 0.05–0.3 seconds at 100% speed, then starts a new flight after exiting.
Fire includes orange, yellow, and
occasional white highlights.

Campfire verification: each strip has two independently flickering fires,
starting at its ends and diffusing toward the center. Check all four fires,
speed/brightness control, and continued animation after disconnect.

The test device applies no current or brightness limiting. Its BLE State appends
a brightness-limit byte of 100 (unrestricted); the iOS brightness label stays plain.


Wobble (ID 32) repeats 12 segments per strip (33% fade from black, 34% at full color, 33% fade to black). Each wing independently randomizes period (5–7.5 simulation seconds) and offset amplitude (10–20% of strip length) each cycle. Eased motion and smooth amplitude transitions prevent jumps. Defaults to W-channel white, supports speed, and renders independently on each wing.

Boing (ID 33) runs independently on each wing. A white W-channel bar, 20% of strip length, starts centered at the measured tip (68/147 of the strip) and moves along the lower edge toward the strip end. At either strip end it compresses by 75% to 5% of strip length like a spring: its center slows continuously to rest at maximum compression, then reverses and accelerates out. Bounce timing matches incoming and outgoing velocities. Each rebound independently chooses a speed from 0.76–1.04 strip lengths per simulation second. Supports speed control. (Not Mirrored) Both boards share the renderer and BLE catalog.

## Test display controls

The colored RGBWings heading and current pattern are centered above the LED
strips. The upper-right status dot is gray when ready/disconnected, green when
connected, and red on BLE failure. The bottom row shows brightness on the left
and speed (or Adjust pixel index/static status) on the right.

Above the values, Prev, Play/Pause, and Next form a row of touch buttons with
cyan pressed highlights. Pause freezes the rendered pixels and animation time;
Play resumes without advancing through the paused time. BLE commands and state
notifications continue while paused. Pattern changes made while paused appear
when playback resumes. Pause is local to the test device and is not a BLE command.

Pacifica (ID 35), TwinkleFox (ID 36), and Lines (ID 37) adapt the supplied FastLED effects to RGBW, with neutral white extracted to W. All support speed control. Pacifica is mirrored; the other two run independently per wing. Both boards share these renderers, and iOS discovers them through the existing BLE catalog. FastLED attribution and the MIT license are in `firmware/licenses/FastLED.txt`.


Cycle Selected cycling uses the same firmware scheduler as the main controller.
Mark patterns in iOS and choose Cycle Selected (below Off), then kill the app: the
TFT pattern name and LED previews must keep advancing every Cycle Time interval.
Reconnection reads the ongoing cycle without restarting it. Prev/Next and Adjust
cancel cycling. Reboot clears cycling and restores the last manual selection.
The State characteristic is now 38 bytes; update the app with both firmware targets.

Run the autonomous cycling tests (including clock wrap, ordering, cancellation,
validation, and no flash-save changes) from the repository root:

```sh
clang++ -std=c++17 -fsanitize=address,undefined -g \
  test_module/test/test_pattern_cycle.cpp firmware/src/Patterns.cpp \
  firmware/src/RGBW_LED.cpp -o /tmp/RGBWings-test-cycle
/tmp/RGBWings-test-cycle
```


Normal pattern changes, including Cycle Selected and the local Prev/Next buttons,
use the shared firmware transition: animate and fade the old effect down for
0.3 real seconds, then start the new effect at black and fade up for 0.3 seconds.
Adjust remains immediate. The TFT name and BLE State report the incoming
selection when accepted, before its fade-in begins.


## LSM9DS1 motion input

Connect the Adafruit LSM9DS1 to the external I2C connector: SDA is GPIO 16,
SCL is GPIO 15, with common GND and power to the breakout VIN. The connector
shares the bus with touch and audio (see the [board specification](https://www.lcdwiki.com/res/ES3C28P/ES3C28P_ES2N28P_Specification_V1.0.pdf)).
Boot probes WHO_AM_I at both 0x6B (default) and 0x6A. If neither responds,
it briefly probes with SDA/SCL reversed, then restores the fixed bus mapping
before initializing touch. A reversed-wiring message means swap only the two
signal wires with power off, then reboot; software cannot leave this shared bus
reversed while retaining touch. No sensor leaves patterns using neutral input.

Accel and gyro run at 119 Hz, +/-4 g and +/-245 degrees/s. Checked Adafruit
BusIO transfers read only these sensors; the magnetometer is unused and need
not be detected. Register settings and scales follow the
[ST datasheet](https://www.st.com/resource/en/datasheet/lsm9ds1.pdf).
The shared MotionSampler converts readings into the same lean, turn, rocking,
footfall, and acceleration inputs as the wings' LSM6DSOX. Failed samples hold
for less than 100 ms, then return neutral until valid data resumes.

Orient the breakout's marked axes as viewed from behind the wearer: +X right,
+Y up, +Z rearward. Sensor orientation, rather than display orientation, controls
motion direction. At rest +Y should read approximately +1 g. Select Liquid Light
and tilt left/right, Feather Fan and turn, then Footfall Ripples and gently move
up/down. Verify touch Prev/Next and pause still work. Disconnect the sensor and
reboot to check neutral fallback; reverse the two signal wires and reboot to
check the Serial diagnostic. Wiring and motion response require hardware checks.

Host checks for motion axes, sample pacing, stale-data fallback/recovery, and
microsecond-clock rollover:

```sh
clang++ -std=c++17 -fsanitize=address,undefined -g \
  test_module/test/test_motion.cpp -o /tmp/RGBWings-test-motion
/tmp/RGBWings-test-motion
```
