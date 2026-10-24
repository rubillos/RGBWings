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

## Shared patterns and BLE

This project compiles the same `WingsBLE`, `WingsController`, `Patterns`,
`WingsState`, and `RGBW_LED` code as the main firmware, using thin source wrappers.
There is no separate test settings model. Both boards use protocol version 5;
update the iPhone app at the same time. See `../protocol/BLEProtocol.md`.

The catalog is generated from polymorphic pattern structs. Rainbow is the startup
pattern; White, Red, Green, Wave, Fire, Sparkles, Flash, Zig Zag, Flap, Campfire, and Off are also available.
Rainbow/Wave mirror their pixels, Fire/Sparkles/Zig Zag/Campfire vary per wing, and all solid
patterns mirror. Off has no speed control; White/Red/Green breathe with adjustable speed. Mirroring is not user
selectable. Brightness affects all RGBW channels; speed ranges from 10–200%.

The screen shows connection status, pattern, brightness, and speed (or Static
pattern). At the bottom are two strips of 144 adjacent 2 x 8 squares, 288 pixels
wide, at x=16 and y=196/226. Each strip displays the actual shared renderer output
with the same gamma and brightness as physical LEDs. The white channel is added
to TFT RGB and clamped, which approximates RGBW rather than reproducing its optics.
Bulk TFT transfers update the two rows at a 60 Hz target. No blocking animation
delays or full-screen redraws are used in the frame loop.

Commands apply at frame boundaries and produce Result indications and changed
State notifications. Settings and animation survive disconnects; reboot restores
Rainbow, brightness 64, and speed 100%. Battery gauges remain unavailable, with
10-second notification heartbeats. Short writes under three bytes are ignored
because NimBLE's write callback cannot return an ATT error.

## Verify

1. Upload, connect with the updated iPhone, and check Rainbow starts moving on
   both strips. The app must show all twelve patterns.
2. Select White, Red, and Green: check breathing and adjustable speed. Select Off to check the hidden speed slider.
3. Select Wave, Fire, Sparkles, Flash, Zig Zag, Flap, and Campfire: speed appears. Adjust it and brightness;
   confirm app/display state, speed restoration, and output intensity.
4. Confirm mirrored patterns match and Fire/Sparkles/Zig Zag/Campfire differ between strips.
5. Disconnect: animation continues. Reconnect: current settings are read back.
6. In nRF Connect subscribe to Result/State. Write `05 07 02 00 80`; Result
   should be `05 07 02 00`. Mode command `05 08 05 00 01` returns Unknown command.
7. Check both battery readings are unavailable. Measure frame timing on hardware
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

The project supplies the display configuration at build time (HSPI, 40 MHz). Touch, audio,
SD card, and the onboard RGB LED are unused. The production wing controller's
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
after 0.1–0.3 seconds at 100% speed, then starts a new flight after exiting.
Flap verification: a horizontal band sweeps from top to bottom of a virtual
circle every three seconds at 100% speed. Fire includes orange, yellow, and
occasional white highlights.

Campfire verification: each strip has two independently flickering fires,
starting at its ends and diffusing toward the center. Check all four fires,
speed/brightness control, and continued animation after disconnect.
