# RGBW Wings BLE Protocol

## Version 5

The main controller and Hoysund test device use the same BLE handler, pattern
objects, command validation, and renderer. The main board outputs RGBW LEDs;
the test board shows those rendered values on its TFT. Both restore the saved
pattern on reboot, defaulting to Wobble before a pattern has been saved. A crash
reset starts in Off and saves Off as the boot pattern until a new selection.
Hardware validation always starts in Off. Boot speed is 100% and boot brightness
is 64/255 on the main controller and 255/255 (100%) on the test device. Settings
remain active after BLE disconnect. The main controller reports battery levels, voltages, and signed currents. The test device reports these readings as unavailable.

Version 5 exposes 37 patterns across two compact binary catalogs. The current State
and Batteries layouts carry brightness limiting and battery telemetry. Earlier
protocol versions are rejected. Adjust is a rendering override with internal ID
65535. Set pattern accepts only catalog IDs.

## Discovery

Local name: `RGBWings`. Advertisements contain the service UUID; discover the
characteristics after connecting. Advertising resumes after disconnect.

All UUIDs have suffix `-6e89-4b4a-a2c4-3f9049e62410`:

| Attribute | UUID prefix | Properties |
| --- | --- | --- |
| Primary service | `9c7a0000` | Service |
| Command | `9c7a0001` | Write with response |
| Result | `9c7a0002` | Read, indicate |
| State | `9c7a0003` | Read, notify |
| Batteries | `9c7a0004` | Read, notify |
| Pattern catalog | `9c7a0005` | Read (binary, long reads) |
| Device info | `9c7a0006` | Read |
| Motion pattern catalog | `9c7a0007` | Optional read (binary, long reads) |

The iPhone subscribes to Result, State, and Batteries. It reads State, Batteries, Device Info,
and both available catalogs before enabling controls. No pairing or bonding is required yet.
One controlling central and one outstanding command are supported.

## Device info

Read `9c7a0006` for three bytes: protocol version `5`, followed by the LED count per strip as a little-endian uint16. The count is nonzero and identical for both strips; both current boards report 147 (`05 93 00`). The app uses this value to limit Adjust indices to `0...count-1`. The existing State count is retained for compatibility. Re-read Device Info on every connection; firmware without this characteristic must be updated.

## Pattern catalog

Catalog encoding: version byte `5`, entry count byte, then each entry as one-byte ID, one-byte flags, and a NUL-terminated UTF-8 name. The complete value is at most 512 bytes. The app also accepts legacy version 5 JSON catalogs. Decoded entries have `id`, `name`,
`flags` (unsigned integer): bit 0 means mirrored, bit 1 means speed support, and bit 2 means color support.
Other bits must be zero. Each characteristic is limited to 512 bytes.
The base catalog contains 30 patterns, including Color (47). IDs 2, 3, 10, 14, 19, 24, 26, 28, 29, 31, and 39 are retired.
Saved selections of the newly removed IDs 10, 14, 19, 24, 26, 29, and 31
restore Wobble; those IDs cannot be selected or included in a cycling mask.
A saved selection of ID 28 loads Heartbeat at boot. The optional motion
catalog uses the same binary encoding for IDs 40–46. An updated app combines
both, rejects duplicate IDs, and orders the merged list alphabetically before
Align, Feather Test, and Off. Older controllers may omit the motion catalog.
The new firmware requires an iOS app that understands the color capability and
38-byte State. Both catalogs come from the renderer's pattern objects. Set Pattern uses the same uint16 ID field for either catalog.
Read the complete value using GATT long reads; CoreBluetooth handles these reads.

| ID | Name | Mirrors | Has speed |
| --- | --- | --- | --- |
| 34 | Bay Bridge | false | true |
| 33 | Boing | false | true |
| 4 | Breathe | true | true |
| 11 | Campfire | false | true |
| 47 | Color | true | false |
| 22 | Color Tide | true | true |
| 15 | Comet | true | true |
| 17 | Embers | false | true |
| 13 | Feather Chase | true | true |
| 43 | Feather Fan | false | true |
| 6 | Fire | false | true |
| 8 | Flash | true | true |
| 38 | FlowField | false | true |
| 41 | Footfall Ripples | true | true |
| 16 | Heartbeat | true | true |
| 20 | Lightning | false | true |
| 37 | Lines | false | true |
| 42 | Liquid Light | false | true |
| 46 | Motion | false | true |
| 25 | Northern Lights | false | true |
| 35 | Pacifica | true | true |
| 23 | Panorama Wave | false | true |
| 27 | Pendulum | false | true |
| 45 | Pendulum Kick | false | true |
| 18 | Rain | false | true |
| 1 | Rainbow | true | true |
| 7 | Sparkles | false | true |
| 21 | Twinkle Constellation | false | true |
| 36 | TwinkleFox | false | true |
| 44 | Wake | false | true |
| 5 | Wave | true | true |
| 40 | Wingtip Trails | false | true |
| 32 | Wobble | false | true |
| 9 | Zig Zag | false | true |
| 30 | Align | true | false |
| 12 | Feather Test | true | true |
| 0 | Off | true | false |

Feather Test (ID 12) illuminates one feather at a time in white on both wings,
from tip to root, then repeats. Each step lasts 0.5 seconds at 100% speed.
The ten installed lower feather edges start at indices 68, 82, 96, 109,
121, 132, 137, 140, 143, and 145. The smooth upper edge (0–67) stays dark.
Brightness and speed apply normally. The command and state wire formats remain version 5;
the iPhone discovers this pattern through the catalog.

Rainbow interpolates an explicit seven-color RGBW palette, including the last-to-first segment, before gamma/brightness conversion.

IDs are stable. Mirroring is not a user setting: mirrored patterns have identical
logical pixels; Fire/Sparkles/Zig Zag/Campfire render different values per wing using shared
pattern, brightness, and speed settings. Breathe uses the selected color over a five-second
cycle at 100% speed. Sparkles are overlapping soft-edged spots, four times their original width, with fast onset
and a slower fade; each wing has a different seeded event stream. Flash creates
paired white pulses launched at random intervals of 0.3–1 second at 100% speed, traveling from the tip toward both roots,
with the same flash on both wings. Its core remains at full intensity during
travel, with spatially softened edges and no temporal fade; global brightness
still scales its output. The pulse timing is deterministic per restart
but irregular within each cycle.
The app hides speed for static patterns and sends no speed command on their
selection. Confirmed speeds are remembered per controller/pattern in the app.
Fire rises inward from both ends of each strip toward the tip, for four flame
origins across the two wings. Each edge and wing has different flame detail,
starting red at the roots and gaining orange, yellow, and occasional white
as the flame detail rises toward the tip.
Zig Zag independently starts a randomly colored dot between 25% and 75% on
each wing, moves toward an edge, reverses after 0.05–0.3 seconds at 100% speed,
and begins a new flight after exiting the opposite edge. Its seeded sequence
restarts on selection, and speed scales its timing.
Campfire (ID 11) is adapted from Mark Kriegsman's Fire2012.
Four independent heat simulations cool, diffuse toward the tip, and spark near
the roots, one per lit strip edge. Heat maps from black through red and yellow to
white, using the RGBW white channel at high temperatures. Simulation runs at
60 steps per pattern-second; speed scales this clock. Catch-up is limited to
eight steps per render after a long pause, preserving responsive BLE handling.
Selection resets the heat and seeded random streams. Campfire is discovered
through the version 5 catalog without changing the wire format or existing IDs.
Brightness remains global across pattern selections. Wave uses the estimated
height of each pixel along its installed edge.

## Adjust mode

Command 5 payload is `[enabled, index_lo, index_hi, color]`: enabled 0/1;
index 0 through pixels-per-wing minus 1; color 0 White, 1 Red, 2 Green, 3 Blue.
The entire 8-byte command validates before changing state. Invalid enabled,
index, or color returns Out of range. Current boards have 147 pixels per wing.
The app reads the count from State instead of hardcoding the index limit.

Adjust overrides normal rendering with exactly one full-intensity pixel on each
wing, independent of requested brightness, allowing mapping even at brightness 0. Current limiting still applies.
White uses W. All other pixels are black. The test visualizer uses the same
special pattern and labels it Adjust. Normal pattern, brightness, and speed are
retained. Disabling Adjust resumes that pattern at its continuously advancing
phase; selecting a normal pattern also exits Adjust and restarts the pattern.
Reboot disables Adjust; disconnect leaves it active like other settings.

The app opens the sheet with index 0 and White, sends acknowledged updates,
and bounds repeated plus/minus presses. Done sends disable and closes only after
confirmed readback. The sheet stays open on failure; disconnect closes it.

## Commands

Unsigned integers; multibyte fields are little-endian. Header:
`[version=5, sequence, command_id, target=0]`, then payload. Sequence wraps at 255.

| ID | Command | Payload | Total length |
| --- | --- | --- | --- |
| 1 | Set pattern | uint16 pattern ID | 6 |
| 2 | Set brightness | uint8 0–255 | 5 |
| 3 | Set speed | uint16 10–200 percent | 6 |
| 5 | Set Adjust | enabled uint8, index uint16, color uint8 | 8 |
| 6 | Set pattern color | uint16 pattern ID, uint16 color | 8 |
| 7 | Battery Level Reset | None | 4 |
| 8 | Set Cycle Selected cycling | enabled uint8, duration uint16, marks uint8[6], speeds uint8[48] | 61 |

Battery Level Reset sends a MAX17048 Quick-Start to each gauge. Both writes are
attempted independently. Result is Applied if both writes succeed, Internal
error if either fails, or Out of range on the test device, which has no gauges.
Updated estimates arrive through regular Batteries notifications.

Target is always 0 (both wings). Command 4 (Set mode) is removed and returns
Unknown command. Set speed on a pattern without speed returns Out of range.
Selecting a different pattern fades the outgoing animation down for 0.3 real
seconds, then restarts the incoming animation at phase zero and fades it up for
0.3 real seconds. Repeated selection of the same pattern restarts immediately.
Brightness and speed changes preserve phase. The app follows selection
of an animated pattern with its remembered speed (default 100%), but never changes
brightness as part of selection. No automatic replay on reconnect.

BLE callbacks enqueue commands without waiting. The rendering task validates
and applies settings atomically on the next available frame, starts any visual
transition, updates State, and sends Result. State identifies the incoming
selection immediately; it becomes visible after the outgoing 0.3-second fade. Notifications are emitted only if State changes.
The renderer targets 60 Hz, skips missed frames, and does not queue LED frames.
The two sequential 0.3-second fades use real time, independently of speed, on
both firmware targets and the Mac simulator. The outgoing pattern continues
animating until black, then the new animation starts. Fading scales all RGBW
channels in LED drive space after gamma/requested brightness, including direct
motion highlights, before current limiting. Requested brightness is unchanged.
Off also uses the transition. Boot and Adjust entry/exit remain immediate.
A new selection during fade-out replaces the destination without restarting the
fade; a selection during fade-in starts fading the visible effect back down from
its current level. Flash's initial half-second wait includes time spent fading
out the previous pattern. Cycle Selected intervals still start when the firmware
selects the next pattern and include its transition.
Physical output failures are logged over serial; a Result confirms settings and
rendering, not successful physical delivery to an LED strip.

### Cycle Selected cycling

Cycle Selected is an app mode row below Off, outside both pattern catalogs. Command 8
configures the shared firmware scheduler atomically:

| Offset | Type | Meaning |
| --- | --- | --- |
| 4 | uint8 | Enabled, 0 or 1 |
| 5 | uint16 | Real seconds per pattern, 30–180 |
| 7 | uint8[6] | Little-endian 48-bit marked-pattern mask; bit n marks catalog ID n |
| 13 | uint8[48] | Speed percent indexed by pattern ID, each 10–200, including unused slots |

Retired IDs in the mask return Unknown pattern. Enabling with an empty mask,
invalid duration/speed, or enabled outside 0/1 returns Out of range. Validation
completes before any settings change. Disabling with an empty mask is valid.
The first enable selects the first marked pattern in iOS list order: alphabetical
normal patterns, then Align, Feather Test, Off. Each dwell starts on the frame
that selects the pattern, using elapsed real microseconds with rollover-safe
arithmetic, independently of animation speed and BLE. Subsequent marked patterns
follow that same list order and wrap. One marked pattern stays on without
restarting its animation. Updates while already active preserve elapsed dwell
and current pattern. After a successful brightness, speed, color, or cycling
configuration command while cycling, the current pattern remains for at least ten
real seconds after the latest such command. If it is unmarked, the next marked
pattern starts after that delay. Brightness and current limiting remain global.
Set Speed updates the current pattern's entry in the firmware speed table.

Cycling continues when the app backgrounds, is killed, or disconnects. State
notifications identify the actual rendering pattern and current cycling
configuration; reconnect reads them without replaying settings. Before the first
command 8 after boot, configured is false, the mask is zero, and duration is 30;
iOS may keep its locally saved draft marks/time. After configuration, State is
authoritative even when cycling is inactive or all marks are cleared.

Set Pattern cancels cycling and restarts the chosen normal pattern. Enabling
Adjust cancels cycling; disabling Adjust does not restart it. Test-display
Prev/Next also cancel cycling. Invalid commands leave cycling unchanged.
Cycling configuration is held in RAM and resets on controller reboot. The boot
pattern remains the last manually selected normal pattern; automatic cycling
transitions never write flash. Crash and hardware-validation boots still use Off.
An older app that does not understand 38-byte State must be updated with firmware.

## Result and errors

Four bytes: `[5, sequence, command_id, status]`. Initial value: `05 00 00 FF`.

| Status | Meaning |
| --- | --- |
| 0 | Applied |
| 1 | Unsupported version |
| 2 | Unknown command |
| 3 | Invalid length |
| 4 | Invalid target |
| 5 | Out of range or setting unsupported by the current state |
| 6 | Unknown pattern |
| 7 | Busy; command not applied |
| 8 | Internal error |
| 255 | No command processed (initial read only) |

Invalid writes leave settings unchanged. Validate length, version, command ID,
target, and payload, in that order. Unknown IDs with at least four bytes return
Unknown command. Writes shorter than three bytes cannot be correlated: they
are ignored, with no State or Result change. NimBLE-Arduino 2.5.1's onWrite
callback cannot return an ATT error, so transport may acknowledge those writes.
A full command queue returns Busy before further validation.

An ATT acknowledgment confirms transport only. Wait up to two seconds for a
matching Result. Result/State updates may arrive in either order. On timeout,
read Result and State without automatically retrying (pattern commands restart
animations). If readback fails, disconnect and reconnect. Indications require a
subscription; the last Result remains readable even if an indication fails.

Example: `05 07 02 00 80` sets brightness 128; Result is `05 07 02 00`.

### Pattern color

Set Pattern Color (command 6) takes the active pattern ID at offset 4 and a color
at offset 6. The target is 0 for both wings. The command requires catalog flag
bit 2 and Adjust must be inactive. It preserves animation phase. The controller
saves each supported pattern's color across pattern changes and power cycles.

Color values 0–359 are fully saturated RGB hues in degrees. Values
`0x1000`–`0x100f` combine full-intensity channels using mask bits 0–3 for
R, G, B, and W respectively. The empty mask produces black. State uses the same
encoding for the selected pattern, including while Adjust temporarily overrides it.

| Pattern | Default color |
| --- | --- |
| Bay Bridge (34) | W-channel white (`0x1008`) |
| Boing (33) | W-channel white (`0x1008`) |
| Flash (8) | W-channel white (`0x1008`) |
| Color (47) | W-channel white (`0x1008`) |
| Breathe (4) | Green (120°) |
| Heartbeat (16) | Red (0°) |
| Rain (18) | Blue (240°) |
| Sparkles (7) | W-channel white (`0x1008`) |
| Twinkle Constellation (21) | W-channel white (`0x1008`) |
| Wave (5) | Blue (240°) |
| Wobble (32) | W-channel white (`0x1008`) |

Bay Bridge, Boing, and Flash use the selected color for their existing intensity
profiles, with W-channel white as their default. Color changes preserve motion and timing.

Color (ID 47) fills every LED on both wings with its saved selected color.
It supports brightness and color selection, with no speed control.

## State

38 bytes. The app also accepts legacy 18-, 19-, 25-, 27-, and 29-byte version 5 State; cycling is disabled in the app for these controllers. Both
wings carry the same requested settings, and each wing has separate current telemetry.

| Offset | Type | Meaning |
| --- | --- | --- |
| 0 | uint8 | Version 5 |
| 1 | uint8 | Read-only mirroring: 0 mirrored, 1 independent rendering |
| 2 | uint16 | Left pattern ID |
| 4 | uint8 | Left brightness |
| 5 | uint16 | Left speed percent |
| 7 | uint16 | Right pattern ID |
| 9 | uint8 | Right brightness |
| 12 | uint8 | Adjust enabled: 0/1 |
| 13 | uint16 | Adjust pixel index |
| 15 | uint8 | Adjust color: 0–3 |
| 16 | uint16 | Pixels per wing |
| 18 | uint8 | Effective brightness percent while limited (0–99), or 100 when unrestricted |
| 21 | uint16 | Right five-minute discharge average in mA, or 65535 when unavailable |
| 23 | uint16 | Left current ceiling in mA |
| 25 | uint16 | Right current ceiling in mA |
| 27 | uint16 | Selected pattern color, or 65535 when unavailable |
| 30 | uint16 | Cycle Time in real seconds, 30–180 |
| 32 | uint8[6] | Little-endian 48-bit marked-pattern mask, bit n = pattern ID n |

Main controller first-boot State with Wobble: `05 01 20 00 40 64 00 20 00 40 64 00 00 00 00 00 93 00 64 FF FF FF FF B8 0B B8 0B 08 10 00 1E 00 00 00 00 00 00 00`.
Mirroring reports 0 while Adjust is enabled; the normal pattern IDs remain stored.
Static patterns retain the speed value, although it has no effect and is hidden
in the app. Readable State is a complete snapshot. Pattern restart with identical
settings still receives success, but does not require a State notification.

## Batteries

Thirteen bytes in order: version (5), left percent, right percent, left current,
right current, left voltage, right voltage, and estimated runtime. Percent 0–100 or 255
for unavailable; 101–254 reserved. The main controller samples both MAX17048
fuel gauges independently once per second, outside animation rendering, and
updates the readable value after sampling. SOC is rounded to the nearest whole
percent and clamped to 0–100. Failed reads or an invalid gauge version report
255 for that battery; each gauge is retried on the next sample. The first sample
is delayed one second after initialization for gauge startup. Current fields
are signed little-endian 16-bit milliamps from the latest INA237 samples.
Positive means discharge, negative means charge, and −32768 means unavailable.
Voltage fields are unsigned little-endian 16-bit millivolts from the MAX17048
gauges, with 65535 indicating an unavailable reading. Each sensor reports
independently. Estimated runtime is an unsigned little-endian 16-bit value at
offset 11, in minutes rounded to the nearest minute and capped at 65534. The
controller divides each pack’s remaining charge (state of charge × 6.6 Ah) by
its own time-weighted discharge current over the preceding 15 seconds and
publishes the shorter estimate. The average uses only observed time, skips
invalid readings, and counts reverse current as zero discharge. Runtime is
65535 (unavailable) if either pack lacks a state-of-charge or current reading,
is charging, or has no positive average discharge current.

Both targets notify once per second. Before the first sample and on the test
device, all readings are unavailable
(`05 FF FF 00 80 00 80 FF FF FF FF FF FF`).
The updated app also accepts legacy three-byte packets (levels only), seven-byte
packets (levels and currents), and eleven-byte packets (levels, currents, and
voltages), and shows missing readings as unavailable.
Update the app before installing this firmware.

## Validation

Build both PlatformIO targets and the iPhone app when changing the contract.
Host tests exercise command errors, atomic state, catalog capabilities, renderer
mirroring/animation, brightness, and iOS decoding. Verify over physical BLE:
scan/connect, all catalog entries, speed visibility, command results, repeated
pattern selection, disconnect/reconnect persistence, and unavailable batteries.
60 Hz scheduling and TFT RGB approximations require hardware validation.

### Expanded pattern catalog

Catalog entries are alphabetical, followed by Align, Feather Test, and Off; stable IDs 0–12 are retained. New IDs:

- 22: Color Tide (mirrors: true, speed: true)
- 15: Comet (mirrors: true, speed: true)
- 17: Embers (mirrors: false, speed: true)
- 13: Feather Chase (mirrors: true, speed: true)
- 16: Heartbeat (mirrors: true, speed: true)
- 20: Lightning (mirrors: false, speed: true)
- 25: Northern Lights (mirrors: false, speed: true)
- 23: Panorama Wave (mirrors: false, speed: true)
- 27: Pendulum (mirrors: false, speed: true)
- 18: Rain (mirrors: false, speed: true)
- 21: Twinkle Constellation (mirrors: false, speed: true)

All added effects are nonblocking. Shared-canvas effects use provisional coordinates with the tip at 68/147 of the strip and roots at the center. Feather Chase steps through the smooth upper edge, then the ten lit feather edges from tip to root. Physical coordinate calibration remains pending. New firmware requires the updated app to decode its compact catalog.

Heartbeat uses a one-second cycle at 100% speed: two soft-edged red pulses launch 0.24 seconds apart and travel from both strip roots to the tip. Each crosses the wing in about 0.43 seconds; after the second exits, the wings stay dark until the next cycle. The second pulse is slightly softer. Speed scales the full rhythm.

Align (ID 30) is static and mirrored: pixels 0–67 on the upper edge are white, and each of the ten lit lower feather edges has its own distinct, saturated solid color. Colors respect global brightness; speed is hidden. The firmware catalog ends with Align, Feather Test, Off. The iOS-only Cycle Selected row follows Off.

The test device starts with brightness bytes at offsets 4 and 9 set to `FF`
(100%); its initial BLE State and TFT display use this value before any command.

### Sensor current limiting State extension

The State current fields represent battery discharge current, not regulated 5V strip
current. Each INA237 sits between the fuel-gauge battery-positive tap and the
shared charger/booster-input junction: IN+ faces the battery, IN- faces the
junction. Positive readings indicate discharge, including booster losses and
controller consumption. Negative charging readings are valid but contribute
zero discharge to limiting and averages; they never cancel earlier discharge.
The Batteries characteristic reports signed instantaneous current separately.
Limiting thresholds apply to battery-side amps.

Each battery has a time-weighted 300-second rolling average, using one-second
buckets with proportional oldest-bucket expiry. At startup only observed time is
averaged. Missing/invalid reads hold feedback and do not insert zero samples.
Each wing independently starts throttling when its average reaches 2.5 A,
ramping its own ceiling down at 0.1 A/s to a minimum of 1.8 A. Its throttling
releases below 2.3 A; its ceiling then recovers at 0.05 A/s to 3 A. Each wing
calculates a candidate brightness scale from its own measured current and
ceiling, starting from the previously applied shared scale. Above its ceiling,
the candidate reduces toward ceiling minus 0.1 A; below ceiling minus 0.2 A it
recovers at one third per second. After calculating both candidates, the lower
scale is applied to both wings, including Adjust, to preserve matched output.

Averages and ceiling are published at most once per second; command responses
and brightness-limit changes remain immediate. Below the iOS heading, a
left-aligned status shows both ceilings, effective brightness, and both averages
when a reduced ceiling or brightness scale is applied. The test board reports
unavailable averages and 3000 mA ceilings because it has no current sensors.
INA237 configuration is continuous shunt-only, 1052 µs conversions averaged
over 16 samples, polled at most every 20 ms. Missing sensors at boot log an error.

Both INA237 boards keep native address 0x40. The second is behind the LTC4316;
its controller-visible address is `0x40 XOR i2c_address_translation` (currently
`0x30` with mask `0x70`). No INA237 address jumper change is needed.

Comet uses a broad bright head and a four-times-longer tapered tail (1.2 strip
lengths, wrapping around the loop). The tail slowly blends between blue and
pure white on the W channel. Both firmware targets use this shared renderer.


Wobble (ID 32) repeats 12 segments per strip (33% fade from black, 34% at full color, 33% fade to black). Each wing independently randomizes period (5–7.5 simulation seconds) and offset amplitude (10–20% of strip length) each cycle. Eased motion and smooth amplitude transitions prevent jumps. Defaults to W-channel white, supports speed, and renders independently on each wing.

Boing (ID 33) runs independently on each wing. A selected-color bar (default W-channel white), 20% of strip length, starts centered at the measured tip (68/147 of the strip) and moves along the lower edge toward the strip end. At either strip end it compresses by 75% to 5% of strip length like a spring: its center slows continuously to rest at maximum compression, then reverses and accelerates out. Bounce timing matches incoming and outgoing velocities. Each rebound independently chooses a speed from 0.76–1.04 strip lengths per simulation second. Supports speed control. (Not Mirrored)

### FastLED effects (IDs 35–37)

Pacifica layers four drifting blue-green ocean palettes with bright whitecaps. TwinkleFox uses deterministic per-pixel clocks, quick attacks, longer incandescent fades, and blends between Retro C9, blue/white, red/green/white, and snow palettes every 30 simulation seconds. Lines spawns an independent particle on each wing every 0.4 simulation seconds with a 2–6 second lifetime, wrapping subpixel trails, and power that reduces velocity and brightness while increasing saturation. These are RGBW adaptations of the supplied FastLED effects; neutral RGB is extracted into W. All use speed-scaled simulation time. These entries use the base version 5 catalog.

FastLED effect brightness is calculated in linear LED drive space, then encoded for the canvas gamma curve; global brightness and current limiting still apply. TwinkleFox normalizes palette peak intensity and starts directly in Retro C9. Lines starts with six pre-rolled spawn intervals and uses additive, wider, longer trails, with up to ten particle slots per wing.

Lines retains stable ID 37 (previously named FastLED-Particles). Pacifica interprets the source wave-offset tempos 301, 401, 503, and 601 as Q8.8 BPM (divide by 256), restoring slow ocean motion at 100% speed.

Pacifica lifts dark ocean colors with a shared RGB gain of `3 / (1 + 2 * peak / 255)` in linear LED space. The gain tapers toward 1 at full intensity, preserving hue and whitecap detail while making the blue-green field brighter. Requested brightness and current limiting still apply.

FlowField (ID 38) adapts FastLED’s moving Lissajous emitter and noise-driven, bilinearly interpolated color advection to a shared 32×24 grid across both wings. LED samples use estimated feather X/Y coordinates; trails have a 0.86 simulation-second half-life. Speed scales simulation time. Not mirrored.

Breathe (ID 4) fades from fully dark to full brightness and back over five simulation seconds. It replaces White, Red, Green, and Blue. Firmware restores a saved selection of a retired breathing ID as Breathe. Speed scales the cycle duration and requested brightness controls the peak.


### Motion patterns (IDs 40–46)

The controller samples its center-mounted LSM6DSOX on motion-pattern frames.
The filtered gravity direction provides sustained lean, the gyro provides
turning and rocking rates, and upward acceleration above gravity triggers
footfall pulses. Effects use speed-scaled animation time. The IMU and impact
debounce use real time. The TFT test device uses an external LSM9DS1 accel/gyro with the same filtering and axis convention, falling back to neutral input when unavailable. Its magnetometer is unused; the BLE protocol is unchanged.

- Wingtip Trails sends a cyan and white comet toward the tip on the wing opposite the turn direction. Faster turns send it farther.
- Footfall Ripples sends overlapping mirrored ripples from the roots. Strong impacts add a white crest.
- Liquid Light pools color in the lowered feathers. The surface overshoots and settles.
- Feather Fan opens successive feather edges from root to tip on the wing opposite the turn direction and folds as the wearer unwinds.
- Wake stirs blue-green ribbons during motion, then fades to dim stars.
- Pendulum Kick drives a damped swing across the combined wing span using side-to-side rocking.
- Motion sends soft rolling color from both tips inward at rest. The rising wing glows blue at the bottom, the lowering wing glows W-channel white at the top, and the wing moving forward during a twist glows red. Estimated vertical velocity throws a shared horizontal white line up or down before it settles and fades.
