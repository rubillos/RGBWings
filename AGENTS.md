# RGBW Wings Development Instructions

## Project
Two 3D-printed wings with addressable RGBW LEDs,
controlled by an ESP32-S3 and an iPhone app.

## Development Timeline
√ 1. Get the ESP32 advertising a custom BLE service.
√ 2. Verify it using nRF Connect on the iPhone.
√ 3. Create a minimal SwiftUI application that scans and connects.
√ 4. Implement one command, such as toggling an LED.
√ 5. Add ESP32 state notifications so the app reflects physical state changes.
√ 6. Add reconnect behavior and protocol versioning. BLE pairing and bonding are pending.

## Hardware Architecture
The file firmware/src/hardware-defs.h specifies the pins and i2c addresses of the various modules.
The firmware and Mac simulator share the LED count in firmware/src/WingStripConfig.h.

## Electrical Components
- Adafruit QT Py ESP32-S3 <https://www.adafruit.com/product/5426>
- 2 x SK6812 RGBW LED strips @ 144 LEDs/m <https://www.amazon.com/dp/B079ZRLMQR>
- 2 × Adafruit NeoPixel Driver BFF <https://www.adafruit.com/product/5645>
- 2 × Lithium Ion Battery Pack - 3.7V 6600mAh <https://www.adafruit.com/product/353>
- 2 × Adafruit MAX17048 LiPoly / LiIon Fuel Gauge and Battery Monitor <https://www.adafruit.com/product/5580>
- 2 × Adafruit INA237 DC Current Monitor <https://www.adafruit.com/product/6340>
- 2 x HiLetgo 5pcs 1A 3.7V Lithium Battery Charging TP4056 <https://www.amazon.com/dp/B0CDWZ9MDC>
- Adafruit LTC4316 I2C Address Translator <https://www.adafruit.com/product/5914>
- Adafruit Qwiic / STEMMA QT 5 Port Hub <https://www.adafruit.com/product/5625>
- Adafruit LSM6DSOX 6 DoF Accelerometer and Gyroscope <https://www.adafruit.com/product/4438>
- Adafruit MAX44009 Wide-range Lux Light Sensor <https://www.adafruit.com/product/6498>
- SPDT Slide Switch <https://www.adafruit.com/product/805>
- 2 × 1N4001 diodes on a small breadboard for the ESP32 supply.

## 3D Filament
- Black: OVERTURE High Speed PETG <https://www.amazon.com/dp/B07PGYHYV8>
- Clear: Atomic PETG PRO 1.75mm <https://www.amazon.com/dp/B0BT757S32>
- Gold: OVERTURE High Speed PETG <https://www.amazon.com/dp/B08DNP42JF>

### Overview
- The project consists of two detachable, 3D-printed wings with individually addressable RGBW LEDs around their perimeters. A central panel houses the ESP32-S3 controller, two batteries, charging electronics, voltage regulators, and battery monitoring circuitry.

- The ESP32-S3 generates all LED animations locally. An iPhone app communicates with the controller over Bluetooth Low Energy (BLE) to select patterns, adjust brightness and animation speed, and monitor battery charge levels.

### Microcontroller
- Adafruit QT Py ESP32-S3 with 8 MB flash and no PSRAM, running the Arduino framework, built with PlatformIO.
- Controls both LED strips independently.
- Uses BLE to communicate with the iPhone.
- The controller restores the last selected pattern on boot. After a panic, watchdog reset, or CPU lockup, it starts and stays in Off until a new pattern is selected. Hardware validation always starts in Off.
- LED animations continue independently of the BLE connection.
- The onboard NeoPixel flashes red ten times at boot, glows blue during initialization, and turns green when wing LED output and BLE advertising are ready.
- The onboard NeoPixel flashes orange for 0.1 seconds when an iOS BLE command arrives and cyan for 0.1 seconds when an animation with a defined cycle starts a new cycle. Orange overrides cyan. Selecting a pattern flashes orange only. Off, Align, Adjust, and continuously evolving effects without a cycle do not trigger cyan.

### LED Strips
- Two SK6812 RGBW LED strips @ 144 LEDs per meter will be used.
- Each wing has 147 LEDs across the upper edge and ten lower feather edges.
- A custom drawing library will be used which includes sub-pixel drawing precision.
- The ESP32's RMT driver sends both strips concurrently, using DMA for the left wing and interrupt-driven RMT for the right wing.
- The LED update rate should be 60Hz

### RGBW LED Wings
- Two detachable 3D-printed wings, each with a perimeter loop of addressable RGBW LEDs.
- The LEDs fit in a channel around the edge of the wing and project their light towards the center via a translucent diffuser layer that extends the whold wing interior.
- Left wing LEDs are installed clockwise.
- Right wing LEDs are installed counterclockwise.
- This arrangement allows corresponding LED positions to use the same logical indexing without reversing one wing in software.
- Each wing connects to the central panel through a short power/data cable.
- The LED strip in each wing goes up the top edge out to the tip, then contining back along the bottom edge.
- The top edge is a smoooth curve.
- The bottom edge has a jagged shape representing the edges of feather tips along the edge.
- Each wing is mechanically secured using three screws.
- Adafruit NeoPixel Driver BFF boards provide LED data signal level shifting.
- Both wings can display identical animations or independent patterns, decided by each pattern.
- When showing white should use just the W channel
- graphics/wing-outline.png shows the shape of the left wing

## Wing 3D Print Details
- Each wing consists of 2 parts:
- Main Body
 - 3 color 3D print in PETG
  - 16mm overall thickness
  - 4 main sections:
   - Outer border - Black, 16mm thick
    - Inset from the outer edge is a 2.5mm trench all the way around that the LED strip sits in
   - Inner area is 5 layers, from the top:
    - 0.6mm thick, has black and transparent areas
    - 14.9mm thick, transparent PETG, for light diffusion
    - 0.5mm, the same as the top layer
  - There is a decorative inlay on the bottom 0.8mm around the perimeter in gold PETG.
  - There is a separate 1.8mm inlay piece the shape of the LED trench to cover the LED strip, in gold PETG.
- Center Brace and Electronics Mount
 - 2 color 3D print in PETG
 - Black
 - Gold decorations
- Printing will be done on a Prusa XL+ with HF0.6mm nozzles

## Slicer Parameters for Wings
- 0.3mm layer thickness (except for layer 0 which is 0.2mm)
- Advanced: Perimeter Threshold Transitioning Angle: 30
- Fill Pattern : Gyroid
- Top Solid Layers: 3
- Bottom Solid Layers: 3
- Minimum Top Shell Thickness: 0.2mm
- Minimum Bottom Shell Thickness: 0.2mm

## LED Strip Physical Layout (for the left wing)
- Wing extends from the lower right to the tip at the upper left
- Strip starts from the lower right, extends along the upper edge, then returns along the lower edge
- The lower edge has a series of serated shapes along the tips of "feathers" along the lower edge
- The LEDs are run along the bottom edges of the first 10 feathers from the tip.
- There are 68 LEDs along the upper edge of the wing.
- The lower edges of the feathers start at the following offsets:
- 1: 68
- 2: 82
- 3: 96
- 4: 109
- 5: 121
- 6: 132
- 7: 137
- 8: 140
- 9: 143
- 10: 145
- Total LED count per wing: 147

## Historical estimated feather and segment lengths
- The upper segment is 511mm
- The first feather is bordered by the top edge and a 141mm segment below
- The remaining feathers have pairs of segments surrounding them (in mm):
-  94, 134
-  77, 113
-  38, 116
-  42, 95
-  34, 47
-  23, 31
-  18, 34
-  25, 22
-  16, 20
-  16, 13
-  13, 13
-  11, 9

### Estimated Feather Vertex Coordinates
Estimated from `graphics/wing-outline.png`; these are visual approximations, not measured geometry (roughly 1–2% of image size, with more uncertainty near the attachment curl).

- Coordinates are normalized to the whole image, including its margins.
- Origin `(0, 0)` is the image's lower-right corner; X increases leftward and Y increases upward. The upper-left corner is `(1, 1)`.
- Conversion from normalized image coordinates: `x = 1 - imageX`, `y = 1 - imageY`.
- Vertex numbering starts at 1 at the lower-right end and increases toward the main upper-left wing tip (feather 13). Traverse the points in this order: `N0, T1, N1, T2, ..., T12, N12, T13`.
- `Tn` denotes the outward tip of feather n; `Nn` denotes the inward notch between feathers n and n+1, following that tip in the traversal above.
- `N0` is an estimated point on the top-edge return toward the strip start, before `T1`. Its position is chosen so `N0–T1` and `T1–N1` have equal Euclidean length in normalized image coordinates (approximately 0.034132). Its placement on the top edge is approximate; the extra decimal places preserve the equal-length construction, not measurement accuracy.
- For animation geometry, interpolate within each lit edge using its installed pixel count. The upper edge runs from `N0` to `T13`. The ten lit feather edges run from `T13` to `N12`, then `T12` to `N11`, continuing through `T4` to `N3`. The intervening edges have no LEDs.

```csv
vertex,x,y
N0,0.111000,0.089311
T1,0.122,0.057
N1,0.151,0.075
T2,0.161,0.044
N2,0.185,0.068
T3,0.193,0.039
N3,0.220,0.061
T4,0.254,0.028
N4,0.271,0.061
T5,0.310,0.022
N5,0.322,0.087
T6,0.401,0.040
N6,0.394,0.085
T7,0.469,0.056
N7,0.450,0.115
T8,0.575,0.110
N8,0.494,0.179
T9,0.732,0.250
N9,0.626,0.247
T10,0.849,0.458
N10,0.761,0.410
T11,0.910,0.667
N11,0.721,0.546
T12,0.919,0.849
N12,0.763,0.672
T13,0.900,0.978
```

### Power System
- Two independent rechargeable batteries, housed in the central panel.
- The batteries are Adafruit Lithium Ion Battery Pack - 3.7V 6600mAh
- Two Pololu U3V70F5 step-up voltage regulators provide regulated 5V power.
- Each regulator has an enable input controlled by a physical switch.
- Two 1N4001 diodes on a small breadboard combine the booster outputs to power the QT Py ESP32-S3 through its 5V pin. Each diode's anode (unbanded end) connects to its own booster's 5V output; both cathodes (banded ends) join at the QT Py 5V pin. Either booster can power the controller, and the diodes block supply backfeed from the QT Py into disabled booster rails. All grounds are common.
- Each LED strip receives power directly from its own booster output.
- Two USB-C powered charging modules with max 1A output will charge the batteries.
- The LED strips each have their power connected in a loop to beginning and end.
- The wings will not be operated while charging.
- The regulator enable switches provide physical power control independent of firmware.
- Two Adafruit INA237 current sensors measure the separate battery currents, at the fuel gauge.
- Use measured current feedback to reduce brightness, with a normal current ceiling of 3A per wing.
- Maintain a separate time-weighted 300-second rolling current average for each wing, using one-second buckets. At startup, average only the observed time.
- Each wing independently starts throttling when its own average reaches 2.5A. Ramp its current ceiling down at 0.1A per second, to a minimum ceiling of 1.8A.
- When that wing's average falls below 2.3A, stop throttling and restore its ceiling at 0.05A per second, up to 3A. The 1.8A value is a ceiling floor, not a minimum actual current draw.
- Calculate both wings' required brightness scales from their respective measured currents and current ceilings before choosing the output scale. Both calculations start from the previously applied shared scale; apply the lower resulting scale (larger reduction) to both wings to keep their output matched, including Adjust mode.
- Above a wing's current ceiling, reduce its candidate brightness scale toward a current target 0.1A below that ceiling. Below 0.2A under its ceiling, allow its candidate scale to recover at one third of full scale per second.
- Poll current sensors at most once every 20ms. Failed or invalid reads hold the previous limiting state and do not add zero-current samples; unavailable sensors at boot are logged.
- Report both rolling averages and both independent current ceilings to iOS through BLE, refreshed once per second, along with effective brightness. Keep requested brightness unchanged.
- While either ceiling is reduced or brightness is limited, show both current ceilings, the shared effective brightness, and available five-minute averages at the upper left below the iOS heading.
- Current limiting is implemented in `firmware/src/CurrentLimiter.h`, sensor polling in `firmware/src/CurrentSensors.cpp`, and BLE telemetry publication in `firmware/src/WingsController.cpp`. Keep `protocol/BLEProtocol.md` synchronized with telemetry changes.
- The test device has no current sensors: report unavailable averages, 3A ceilings, and unrestricted brightness.
- The main controller starts at 64/255 requested brightness (about 25%). The test device starts at 255/255.

### Battery Monitoring
- Two MAX17048 fuel-gauge ICs monitor the batteries independently.
- One MAX17048 uses an I2C address-changing adapter so both fuel gauges can share the ESP32-S3's I2C bus.
- Battery state-of-charge values are reported to the iPhone through BLE.
- A gauge automatically receives a Quick-Start when its charge is below 10% and its voltage is above 4.0 V. Each gauge triggers independently, once per occurrence of the condition.
- The iPhone displays the charge level of each battery separately.
- The Batteries characteristic publishes both levels, MAX17048 voltages in millivolts, and signed INA237 current readings once per second. Negative current indicates charging. The same characteristic reports estimated runtime in minutes, using the shorter of the two pack estimates. Each estimate divides the remaining charge (reported state of charge × 6.6 Ah) by the time-weighted discharge current over the previous 15 seconds.

### Sensors
- The Adafruit LSM6DSOX is mounted at the center of the bracket, upright and facing directly rearward. The firmware maps sensor +X toward the wearer’s right, +Y up, and +Z rearward. It uses filtered gravity for lean, gyro rates for turning and rocking, and vertical acceleration for footfalls. The display test device uses an external Adafruit LSM9DS1 accel/gyro on its shared I2C port (SDA GPIO 16, SCL GPIO 15), with the same axis convention and motion filtering. Boot diagnoses reversed SDA/SCL wiring and restores the touchscreen bus mapping; unavailable motion uses neutral input.
- An Adafruit Adafruit MAX44009 will provide ambient light level detection for auto brightness on the LEDs.

### Mechanical Design
- Central electronics panel contains the controller, batteries, regulators, chargers, and battery monitoring hardware.
- Two removable wings attach to the panel with three screws each.
- Each wing has a short cable carrying LED power, ground, and data.
- The modular design allows wings to be detached without disassembling the central electronics enclosure.

## Debug Mode
- The app should be able to enable a debug mode.
- A single LED will light, with the position of the light controlled via the app.
- The position index will be displayed in the app.
- Used for mapping the indexes of the various "feathers" around the edges for use in patterns.

## Firmware Design Considerations
- Use hardware-supported LED output, preferably ESP32-S3 RMT, or the new LCD_I80 based code, plus DMA, to minimize CPU overhead.
- Avoid blocking animation routines so BLE communication remains responsive.
- Switching normal patterns (including Cycle Selected and Off) fades the outgoing animation to black over 0.3 real seconds, then starts the incoming animation and fades it up over 0.3 real seconds, independent of speed. Apply the fade after gamma/requested brightness, including direct-output pixels, before current limiting. Boot, Adjust entry/exit, and repeated selection of the same pattern remain immediate. During rapid selections, use the latest target and avoid brightness jumps.
- Support RGBW color handling throughout the rendering pipeline.
- Preserve fractional/subpixel positioning and blending in the existing custom drawing code.
- Support synchronized and independent animation behavior between wings.
- Keep battery monitoring independent of animation rendering.
- Report current pattern, brightness, speed, and both battery charge levels through BLE.
- Maintain animation operation if the iPhone disconnects.
- Use Adafruit libraries for the various sensors and devices when available.

## Logging
- The main device firmware should output a status line to Serial once per second with:
-  Number of updates to the led strips
-  Last patter draw duration
-  Last transmit duration to led strips
-  Battery charge percentage and measured voltage for each battery
-  Active pattern and requested brightness
-  Average current consumption of each strip
-  Any current limit in place on either strip

## Firmware
- Arduino framework
- PlatformIO build system
- C++
- NimBLE-Arduino for Bluetooth LE
- ESP32 generates all LED animations locally

## Hardware Validation
- The hardware-validation build uses the assembled 147-LED strips and starts in Off.
- The various i2c devices should be validated, logging each
- For LED output testing, use Align to check edge boundaries and Adjust to step a single LED through each strip in white, red, green, and blue.

## Pattern List

Keep descriptions in firmware catalog order: alphabetical, followed by Align, Feather Test, and Off.
Treat the shared firmware pattern definitions and catalogs as the source of truth. Whenever patterns are added, removed, renamed, reordered, or changed, update this description list and the pattern documentation in `README.md`, `protocol/BLEProtocol.md`, and affected platform READMEs in the same change. Keep names, IDs, counts, order, defaults, capabilities, and behavior synchronized with both the base and motion catalogs.

- Bay Bridge (ID 34) - Slowly evolving selected-color 3D Perlin noise sampled across both wings using wing coordinates and time. Defaults to W-channel white and supports color selection and speed control. (Not Mirrored)
- Boing (ID 33) runs independently on each wing. A selected-color bar (default W-channel white), 20% of strip length, starts centered at the measured tip (68/147 of the strip) and moves along the lower edge toward the strip end. At either strip end it compresses by 75% to 5% of strip length like a spring: its center slows continuously to rest at maximum compression, then reverses and accelerates out. Bounce timing matches incoming and outgoing velocities. Each rebound independently chooses a speed from 0.76–1.04 strip lengths per simulation second. Supports speed control. (Not Mirrored)
- Breathe (ID 4) - The selected color fades from fully dark to full brightness and back over five simulation seconds. Defaults to green. Replaces White, Red, Green, and Blue. (Mirrored)
- Campfire - Adapt Mark Kriegsman's FastLED Fire2012 fire simulation.
-  Four independent fires should be run, one from each end of each strip.
- Color (ID 47) - All LEDs on both wings show the selected color. Defaults to W-channel white. (Mirrored; no speed control)
- Color Tide - Color fills upward and recedes across a horizontal line, transitioning into the next hue. The line travels at constant speed, takes 1.25 simulation seconds in each direction, and reverses immediately at each end. Calculate each pixel's height from the estimated feather vertices above, interpolating within each lit edge by its installed pixel count; model the smooth upper edge as a straight line from N0 to T13. (Mirrored)
- Comet - A bright blue-white core travels continuously around the strip with a tapered tail that spans 40% of the loop and slowly blends between blue and white. (Mirrored)
- Embers - Independent rising orange points that fade as they rise. (Not Mirrored)
- Feather Chase - Chase the smooth upper edge, then the ten lit feather edges from tip to root. Each fade lasts 1.5 simulation seconds; start the next step when the previous step is 20% faded (80% brightness), allowing fades to overlap, with slowly changing color. (Mirrored)
- Feather Fan (ID 43) - The lit feather edges open from root to tip on the wing opposite the turn direction, then close as the wearer unwinds. (Not Mirrored)
- Fire - flaming from the bottom up. (Not Mirrored)
-  The flames should go "up" from all 4 ends of the strips.
-  The flame color should go from red up to some oraneg and even occasional yellow or white.
- Flash - The first flash starts after 0.5 real seconds, regardless of speed. Subsequent intervals and motion remain speed-scaled. A bright selected-color flash (default W-channel white) randomly (between 0.3s and 1s) travels down both edges of the wing. The flash stays full brightness.
- FlowField (ID 38) - A moving rainbow Lissajous line paints a shared 2D field across both wings; noise-driven advection carries the colors into fading trails. Based on FastLED FlowField, with a 0.86 simulation-second trail half-life and speed control. (Not Mirrored)
- Footfall Ripples (ID 41) - Steps and landings send overlapping ripples outward from both roots, with a W-channel crest on strong impacts. (Mirrored)
- Heartbeat - Two soft pulses in the selected color (defaults to red) travel from both strip roots toward the wing tip. (Mirrored)
- Lightning - An expanding blue-white pool flashes at one randomly selected wing tip, transitioning to a visible red afterglow that fades through dark red; a very fast blue-white dot with a blue tail shoots toward the root along either the top or bottom edge. Strikes occur at random intervals from 0.3 to 1 simulation second; afterglows can overlap. (Not Mirrored)
- Lines (ID 37) - Independent wrapping particles with subpixel trails, 2–6 second lifetimes, and decreasing speed/brightness with increasing saturation. Spawns every 0.4 simulation seconds per wing. (Not Mirrored)
- Liquid Light (ID 42) - Color pools on the lowered side, sloshes as the wearer leans, and settles when still. (Not Mirrored)
- Motion (ID 46) - Rolling color ripples inward from both tips at rest. Lean adds blue at the bottom of the rising wing and direct W-channel white at the top of the lowering wing. At full lean response the lowered tip uses 100% white independent of requested brightness, subject to current limiting. A twist adds red on the wing rotating forward. Motion estimates vertical velocity by integrating gravity-corrected acceleration with a five-second decay time constant and a 0.035 g deadband to suppress sensor bias. Upward or downward motion throws a shared horizontal white line in that direction, then the line settles and fades. The line responds above 0.075 m/s and reaches full response at 0.55 m/s. (Not Mirrored)
- Northern Lights - Moving green-to-blue curtains extend across the combined wing span. (Not Mirrored)
- Pacifica (ID 35) - FastLED ocean waves with four blue-green layers and whitecaps. (Mirrored)
- Panorama Wave - A broad blue band sweeps across the combined span of both wings. (Not Mirrored)
- Pendulum - A glow swings across the combined wing span, cycling smoothly through red, orange, yellow, green, cyan, blue, purple, W-channel white, and back to red over 16 simulation seconds. (Not Mirrored)
- Pendulum Kick (ID 45) - Rocking drives a damped colored glow across both wings. (Not Mirrored)
- Rain - Independent falling droplets and trails in the selected color (defaults to blue). (Not Mirrored)
- Rainbow - the colors rotate around the strip once every three simulation seconds.
- (Rainbow should use a list of colors and then fade between them, smoothly fading from the last color to the first)
- Sparkles - flashes of soft edged spots in the selected color (defaults to W-channel white) appearing and then fading away, with independent random spawn intervals of 0.075–0.25 simulation seconds per wing and overlapping 0.8-second lifetimes. (Not Mirrored)
- Twinkle Constellation - Persistent soft stars in the selected color (defaults to W-channel white) pulse independently on each wing at angular rates of 1.6–3.4 radians per simulation second. (Not Mirrored)
- TwinkleFox (ID 36) - FastLED twinkles with independent pixel clocks, incandescent fades, and slowly changing holiday palettes. (Not Mirrored)
- Wake (ID 44) - Movement stirs blue-green ribbons that fade into dim stars at rest. (Not Mirrored)
- Wave - A gentle wave in the selected color (defaults to blue) travels from top to bottom. (Mirrored)
- Wingtip Trails (ID 40) - A cyan-white comet advances toward the tip on the wing opposite the turn direction and fades when rotation stops. Faster turns send it farther. (Not Mirrored)
- Wobble (ID 32) is the first-boot default and repeats 12 segments per strip: 33% fade from black, 34% full selected color, 33% fade to black. Defaults to W-channel white. Each wing independently randomizes its oscillation period from 5–7.5 simulation seconds and offset amplitude from 10–20% of strip length each cycle, with eased motion and smoothly changing amplitude. (Not Mirrored)
- Zig Zag - Separatel on each wing, a bright randomly colored dot appears somewhere between 25% and 75% of the length with a quick velocity in a random direction. The dot is three times its original width. At a random time between 0.05 and 0.3 seconds it reverses direction.
-  The speed should be very fast.
-  Once the dot has left the wing, the cycle repeats.
- Align - Show the smooth upper edge in white, dimmed to 30% opposite the first feather at the tip, and each successive feather edge in a distinct saturated color to check strip alignment. (Mirrored; no speed control)
- Feather Test - Light one installed lower feather edge at a time in white, cycling from tip to root. The smooth upper edge stays dark. (Mirrored)
- Off
- Saved selections of removed IDs 10, 14, 19, 24, 26, 29, and 31 restore Wobble. These IDs are never reused and are rejected in pattern commands and cycling masks.
- The normal BLE catalog contains 37 patterns (IDs 0–47 with 2, 3, 10, 14, 19, 24, 26, 28, 29, 31, and 39 retired), defined in `firmware/src/Patterns.cpp`. IDs 40–46 use a separate read-only motion catalog so each GATT value fits within 512 bytes. Keep this list synchronized with both catalogs.
- All normal patterns support speed control except Off, Align, and Color. Adjust is separate from the normal catalog and has no speed control.
- Note: whether a pattern is mirrored or not is a pattern property, not changeable by the user
- Note: some patterns have speed, some do not. The iOS app should not show a speed slider if it's not available.

- There is a "Special" pattern for "Adjust" mode which just shows a single color dot on both wings, as directed by the ios app.

## Pattern Structure
- Patterns should be handled by a struct with internal methods that can be overriden
- The pattern exposes properties: if it mirrors the wings, if it has speed

## iOS
- SwiftUI
- CoreBluetooth
- iOS app acts as BLE central

## iOS App UI
- When disconnected it scans by service UUID and connects to the first available controller.
- The disconnected screen heading is "Finding your wings"; scanning is automatic, with no Scan again button.
- Hide the redundant "Looking for wings nearby…" status below that heading; keep connection progress and Bluetooth errors visible.
- The connection timeout banner uses white text on a red background, stays visible for five seconds, then fades out over 0.3 seconds. Replacing or clearing the message cancels its pending dismissal.
- When connected the screen is split 2/3 top, 1/3 bottom.
- The top portion shows a list of all of the patterns available. Use compact rows with a 26-point minimum list row height and 22-point pattern-name/checkbox controls.
- Each pattern has an independent checkbox on the right for marking it for cycling. Marks and Cycle Time are saved locally and sent to the controller with BLE command 8.
- Cycle Selected is the last list row, below Off. Its loop icon aligns with the left edge of the other pattern names. It starts firmware-owned cycling through marked patterns in list order, wrapping at the end. It is disabled with no marks or on firmware without cycling support.
- During Cycle Selected mode, show a Cycle Time slider below the other sliders, from 30 seconds to 3 minutes per pattern. Highlight the entire current-pattern row in cyan instead of showing a round check mark, and scroll it into view on firmware State notifications. Also highlight Cycle Selected while cycling is active. Tapping a pattern name cancels cycling and selects that pattern, including during an outstanding command.
- Firmware cycling continues when the app backgrounds, disconnects, or is killed. Reconnection restores the controller's active mode, marks, interval, and current pattern without restarting it. Enabling Adjust or unmarking all patterns cancels cycling. Per-pattern speeds are supplied by iOS and retained in firmware RAM, while brightness stays global. Cycling configuration is cleared on controller reboot; the last manually selected pattern is restored (Off after a crash). Automatic transitions never save to flash. Both firmware targets share the implementation.
- Motion-reactive patterns show the `figure.walk.motion` symbol to the left of their names, in the same primary text color as the names. VoiceOver announces them as motion reactive.
- The bottom portion has a brightness slider and a speed slider.
- For Bay Bridge, Boing, Breathe, Color, Flash, Heartbeat, Rain, Sparkles, Twinkle Constellation, Wave, and Wobble, show a Color Selection row above Brightness, with the same control height. The button on the left switches between a spectrum slider and four independent RGBW toggles. The controller saves the selected color per pattern across power cycles.
- The brightness slider's position is maintained globally. Send brightness continuously while dragging, retaining only the latest unsent value while BLE commands are in flight. Keep dragging enabled during command confirmation and preserve the slider's position until the final value is acknowledged. Clear queued drag values on command failure or disconnect.
- The speed slider's position is maintained per pattern, and ranges from 10% to 200%
- The text on the screen should not flicker when commands are sent to the device.
- In the very bottom corners should be the left and right battery indicators: a horizontal gray battery outline with a colored bar graph inside indicating battery level.
- Do not show "Left" or "Right" in the labels.
- Battery bars are green above 20%, orange above 10% through 20%, and red at 10% or below.
- Level values in the Batteries panel use the same colors as the main battery bars; unavailable levels are gray.
- Tapping either battery opens a dismissible panel with estimated runtime, both live levels, voltages, signed currents, and current limiting status.
- In the Batteries panel, current values are green when charging (negative), red when discharging (positive), and neutral at zero. Do not show a separate Charging line.
- In the Batteries panel, voltage values are red below 3.3 V, orange from 3.3 V to below 3.6 V, green from 3.6 V to below 4.15 V, and blue at 4.15 V or higher (near full charge). Unavailable voltages remain neutral.
- The Battery Level Reset button below the Current Limiting section in the Batteries panel sends a Quick-Start command to both MAX17048 gauges.
- Each battery gauge is 15% of the screen width.
- The large "RGBWings" should have a green dot in front of it.
- Remove the small green dot and "RGBWings"
- In the bottom center there should be an "Adjust" button.
- Adjust brings up a sheet with the heading "Adjust" and puts the device in adjust mode.
-  It shows a pixel index number with + plus and minus buttons
-  Holding plus or minus make them repeat
-  There is a color selector which has 4 squares: White, Red, Green, Blue. White is the default.
- The number selector should be below the color selector.
- The done button should not flash when commands are sent/received.
- The "Updating" indicator shoudl not show if plus/minus are held down.

## MacOS App
- MacOS App (RGBWings-Sim) is a Mac based simulator for the wings
- Single window app that shows an outline of the two wings.
- Popup menu allows selection of the pattern to simulate.
 - Arrow keys move to next/previous pattern.
- Within the outlines of the two wings the leds should be viualized the way light would emit from each LED.
 - In the direction it would shine.
 - With a falloff as the light spreads.
 - Overlapping and accumulating with the leds around it.
 - Clipped to the outer shape of the wing.
 - Overlap graphics/wing-outline.png, making the black portions opaque and the white portions transparent.
 - This will allow the light to show through as on the physical wings.
- A "Falloff" slider allows adjsting how far each LED shines.
- The simulation should use the same pattern code and animate the way the real wings will.

## Test Device
- A hoysund 2.8 inch ESP32-S3 + Display will be used for testing
- The regular TFT display shows the current pattern, brightness, and speed. The enabled wing preview shows the pattern name and both outlines.
- The device should advertise it's pattern list
- The device should respond to requests from the iOS app
- The test device firmware should be kept up to date with the main firmware
- In the lower portion of the screen (where the synchronized and battery message was), add an LED visualizer
- It should have two strips of 147 rectangles showing the pattern results
- The test device should run the pattens like the main firmware would
- When in Adjust mode, the LED indicators should respond as the main firmware would. The pattern should show as "Adjust"

## Communication
- BLE GATT
- ESP32 acts as peripheral
- Shared protocol documented in protocol/BLEProtocol.md

## Requirements
- All patterns must be selectable from the iPhone.
- Brightness and speed must be adjustable.
- Two battery charge levels must be reported.
- Animations must continue when BLE disconnects.

## Development Rules
- Changes to BLE commands must update both platforms.
- Keep BLE protocol documentation synchronized.
- Build both projects after cross-platform changes.
- Do not change hardware pin assignments without approval.
- Do not introduce blocking delays into LED animation code.
- In general, except for things like indexes, do not use single character variable or parameter names.
- Keep this AGENTS.md file up to date.
