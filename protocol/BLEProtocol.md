# RGBW Wings BLE Protocol

## Version 5

The main controller and Hoysund test device use the same BLE handler, pattern
objects, command validation, and renderer. The main board outputs RGBW LEDs;
the test board shows those rendered values on its TFT. Both start on Rainbow,
brightness 64/255, speed 100%. Settings remain active after BLE disconnect and
reset on reboot. Battery gauges are not implemented: both report unavailable.

**Update the iPhone app and both boards together.** Version 5 packs catalog
capabilities into flags so all twelve patterns fit within 512 bytes. It adds
Zig Zag (9) and Flap (10); existing pattern IDs and the 18-byte State layout
remain unchanged. Earlier protocol versions are rejected. Adjust remains a
special rendering override, not a catalog entry; its internal ID 65535 is not
accepted by Set pattern.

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
| Pattern catalog | `9c7a0005` | Read (UTF-8 JSON, long reads) |

The iPhone subscribes to Result/State/Batteries and reads State, Batteries, and
catalog before enabling controls. No pairing or bonding is required yet.
One controlling central and one outstanding command are supported.

## Pattern catalog

Catalog shape: `{"version":5,"patterns":[...]}`. Each entry has `id`, `name`,
`flags` (unsigned integer): bit 0 means mirrored, bit 1 means speed support.
Other bits must be zero. Maximum encoded size is 512 bytes.
The catalog is generated from the exact pattern objects used by the renderer.
Read the complete value using GATT long reads; CoreBluetooth handles these reads.

| ID | Name | Mirrors | Has speed |
| --- | --- | --- | --- |
| 1 | Rainbow | true | true |
| 2 | White (breathing) | true | true |
| 3 | Red (breathing) | true | true |
| 4 | Green (breathing) | true | true |
| 5 | Wave | true | true |
| 6 | Fire | false | true |
| 7 | Sparkles | false | true |
| 8 | Flash | true | true |
| 9 | Zig Zag | false | true |
| 10 | Flap | true | true |
| 11 | Campfire | false | true |
| 0 | Off | true | false |

Rainbow interpolates an explicit seven-color RGBW palette, including the last-to-first segment, before gamma/brightness conversion.

IDs are stable. Mirroring is not a user setting: mirrored patterns have identical
logical pixels; Fire/Sparkles/Zig Zag/Campfire render different values per wing using shared
pattern, brightness, and speed settings. White uses the RGBW white channel. White/Red/Green breathe over a five-second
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
each wing, moves toward an edge, reverses after 0.1–0.3 seconds at 100% speed,
and begins a new flight after exiting the opposite edge. Its seeded sequence
restarts on selection, and speed scales its timing. Flap maps the strip onto
a circle with its seam at one side, sweeping a horizontal blue/cyan band from
top to bottom every three seconds at 100% speed, identically on both wings.
Campfire (ID 11) is adapted from Mark Kriegsman's Fire2012.
Four independent heat simulations cool, diffuse toward the tip, and spark near
the roots, one per half-strip. Heat maps from black through red and yellow to
white, using the RGBW white channel at high temperatures. Simulation runs at
60 steps per pattern-second; speed scales this clock. Catch-up is limited to
eight steps per render after a long pause, preserving responsive BLE handling.
Selection resets the heat and seeded random streams. Campfire is discovered
through the version 5 catalog without changing the wire format or existing IDs.
Brightness remains global across pattern selections. Wave currently assumes
upper root at index 0, tip halfway, and lower root at the end; the top edge
uses a smooth arc and the bottom edge an approximate slope. Exact tip and jagged
feather positions still need measurement.

## Adjust mode

Command 5 payload is `[enabled, index_lo, index_hi, color]`: enabled 0/1;
index 0 through pixels-per-wing minus 1; color 0 White, 1 Red, 2 Green, 3 Blue.
The entire 8-byte command validates before changing state. Invalid enabled,
index, or color returns Out of range. Current boards have 144 pixels per wing.
The app reads the count from State instead of hardcoding the index limit.

Adjust overrides normal rendering with exactly one full-intensity pixel on each
wing, independent of global brightness, allowing mapping even at brightness 0.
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

Target is always 0 (both wings). Command 4 (Set mode) is removed and returns
Unknown command. Set speed on a pattern without speed returns Out of range.
Selecting a pattern restarts its phase, including repeated selection of the same
pattern. Brightness and speed changes preserve phase. The app follows selection
of an animated pattern with its remembered speed (default 100%), but never changes
brightness as part of selection. No automatic replay on reconnect.

BLE callbacks enqueue commands without waiting. The rendering task validates
and applies them atomically on the next available frame, renders the new settings,
updates State, and sends Result. Notifications are emitted only if State changes.
The renderer targets 60 Hz, skips missed frames, and does not queue LED frames.
Physical output failures are logged over serial; a Result confirms settings and
rendering, not successful physical delivery to an LED strip.

## Result and errors

Four bytes: `[5, sequence, command_id, status]`. Initial value: `05 00 00 FF`.

| Status | Meaning |
| --- | --- |
| 0 | Applied |
| 1 | Unsupported version |
| 2 | Unknown command |
| 3 | Invalid length |
| 4 | Invalid target |
| 5 | Out of range or speed unsupported by selected pattern |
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

## State

Exactly 18 bytes. The existing two-wing layout is retained, but both halves
always carry the same settings; independent rendering is a pattern property.

| Offset | Type | Meaning |
| --- | --- | --- |
| 0 | uint8 | Version 5 |
| 1 | uint8 | Read-only mirroring: 0 mirrored, 1 independent rendering |
| 2 | uint16 | Left pattern ID |
| 4 | uint8 | Left brightness |
| 5 | uint16 | Left speed percent |
| 7 | uint16 | Right pattern ID |
| 9 | uint8 | Right brightness |
| 10 | uint16 | Right speed percent |
| 12 | uint8 | Adjust enabled: 0/1 |
| 13 | uint16 | Adjust pixel index |
| 15 | uint8 | Adjust color: 0–3 |
| 16 | uint16 | Pixels per wing |

Initial State: `05 00 01 00 40 64 00 01 00 40 64 00 00 00 00 00 90 00`.
Mirroring reports 0 while Adjust is enabled; the normal pattern IDs remain stored.
Static patterns retain the speed value, although it has no effect and is hidden
in the app. Readable State is a complete snapshot. Pattern restart with identical
settings still receives success, but does not require a State notification.

## Batteries

Three bytes: `[5, battery_1_percent, battery_2_percent]`. Percent 0–100 or 255
for unavailable; 101–254 reserved. Both targets currently return `05 FF FF`
and notify every ten seconds for subscribed clients. Do not confuse unavailable
with zero charge. Future fuel-gauge sampling must be independent of rendering.

## Validation

Build both PlatformIO targets and the iPhone app when changing the contract.
Host tests exercise command errors, atomic state, catalog capabilities, renderer
mirroring/animation, brightness, and iOS decoding. Verify over physical BLE:
scan/connect, all catalog entries, speed visibility, command results, repeated
pattern selection, disconnect/reconnect persistence, and unavailable batteries.
60 Hz scheduling and TFT RGB approximations require hardware validation.
