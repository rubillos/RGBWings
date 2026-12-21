# RGBWings iPhone app

Open `RGBWingsApp.xcodeproj`, select RGBWingsApp and a physical iPhone, confirm
signing for your account, and Run. The existing iOS 27.0 target and signing team
are preserved. Allow Bluetooth when prompted. The app is for foreground control.

## Version 5 behavior

Update both firmware targets and the app together. The app rejects older protocol
versions. It scans by service UUID, automatically connects to the first available controller, discovers the
characteristics, subscribes, and reads the catalog, device info, State, and Batteries.

The upper two-thirds shows patterns. Battery gauges sit in the bottom left and
right corners, each 15% of the screen width. The bars are green above 20%, orange
from 11% through 20%, and red at 10% or below. An unavailable mark appears when
there is no reading. Tap either gauge for estimated runtime until the first pack
is depleted, both live levels, voltages, signed battery currents, and current limiting status. Tap Done to dismiss
the panel. The lower third shows global brightness and, only for patterns
with speed support, a speed slider from 10–200%. The catalog's `flags` byte
specifies mirroring (bit 0), speed support (bit 1) and color selection (bit 2).
Each pattern determines mirroring. Align, Color and Off hide speed. Bay Bridge,
Boing, Breathe, Color, Flash, Heartbeat, Rain, Sparkles, Twinkle Constellation,
Wave and Wobble show Color Selection above Brightness.
Use the left button to switch between the spectrum slider and independent R, G, B, and W toggles.
Each pattern's color is saved on the controller.

Pattern selection sends Set pattern, then a remembered speed only for animated
patterns. Confirmed speed is stored per controller/pattern, default 100%.
Brightness is never reset by pattern selection. Reconnect reads the controller's
current values instead of replaying stale UI state. Brightness writes happen
continuously while dragging. One BLE command remains in flight at a time; newer
drag values replace the single unsent brightness value, which is sent after the
current command batch and readback finish. The slider stays interactive during
confirmation and doesn't jump back to intermediate readbacks after release.
Duplicate confirmed values are skipped. Command failure/disconnect discards the
unsent value. Speed and Cycle Time still write on release.

Use the checkbox to the right of each pattern to mark it for cycling. **Cycle Selected**
is the last row, below Off. It starts with the first marked pattern and repeats
marked patterns in list order. It is disabled until at least one available
pattern is marked and the controller supports firmware cycling (38-byte State).
The Cycle Time slider below the other controls sets 30–180 real seconds per
pattern. The app sends the marks, interval, and remembered speeds to the
controller with command 8. **Cycling runs in the firmware and continues when the
app backgrounds, is killed, or disconnects.** Reconnecting reads the controller's
active mode, marks, duration, and current pattern without restarting the cycle.
Marks and duration are also saved locally for reuse after a controller reboot.
A single marked pattern stays on without restarting. Brightness, speed, color
and cycling changes delay automatic advancement until at least ten seconds
after the latest edit. Unmarking the current pattern while others remain
marked advances to the next one after that delay. Tapping a pattern name
cancels cycling and selects it, even while a command is finishing.
Enabling Adjust or unmarking all patterns also cancels
cycling. Reboot clears cycling and restores the last manually selected pattern;
automatic transitions do not write flash. The current pattern has a full-row cyan highlight and scrolls into view on
notifications. Cycle Selected is also highlighted while cycling is active. Update both firmware targets and
the app together for this feature.

Commands are serialized and require application Result acknowledgment. The app
rereads State after confirmation and reads Result/State on timeout without retry.
Controls are disabled during discovery. While a command is outstanding, other controls
are gated without changing control colors or inserting progress text; brightness
remains interactive and coalesces drag updates. There are no
Cancel or Disconnect toolbar buttons. The sliders sit 20 points above the bottom battery bar; the pattern list fills the remaining space above the brightness controls.
Disconnection returns to scanning and automatically connects when a controller becomes available again.
If several controllers are nearby, the first one discovered is used.
Bluetooth-off, denied permission, incompatible data, and connection failures are
shown. The test device reports unavailable battery levels, voltages, and currents.

Both firmware targets now execute the same patterns and commands. The Hoysund
screen shows their rendered frames; the main controller drives the actual LEDs.

## Validation

From the repository root:

```sh
xcodebuild -project ios/RGBWingsApp.xcodeproj -scheme RGBWingsApp \
  -destination 'generic/platform=iOS Simulator' \
  -derivedDataPath /tmp/RGBWings-DerivedData CODE_SIGNING_ALLOWED=NO build
xcrun swiftc -module-cache-path /tmp/RGBWings-SwiftCache \
  ios/RGBWingsApp/PatternCycle.swift ios/RGBWingsApp/WingsProtocol.swift ios/tests/ProtocolChecks.swift \
  -o /tmp/RGBWings-ProtocolChecks
/tmp/RGBWings-ProtocolChecks
xcrun swiftc -module-cache-path /tmp/RGBWings-SwiftCache \
  ios/RGBWingsApp/PatternCycle.swift ios/tests/PatternCycleChecks.swift \
  -o /tmp/RGBWings-PatternCycleChecks
/tmp/RGBWings-PatternCycleChecks
```

On hardware, check all patterns, speed visibility, saved per-pattern speeds and colors,
global brightness, readback after reconnect, and animations continuing without
the phone. Test Bluetooth-off/permission states and reconnect after board power
loss. Simulator builds validate compilation; physical BLE requires an iPhone.
Drag brightness slowly and rapidly to both endpoints, release while an update
is pending, and verify live wing output plus the final confirmed slider position.
Also check dragging during a pattern selection and disconnecting mid-drag;
reconnection must use controller readback rather than a queued stale value.
For cycling, cold-launch the app, mark two patterns, choose Cycle Selected with Cycle
Time at 30 seconds, and verify advancement and scrolling through both patterns
and back to the first. Kill the app and verify at least two further transitions
on the wings/test display. Reopen and verify Cycle Selected, Cycle Time, marks, and
the actual current pattern are restored without restarting playback. Also check
unmarking the current/last pattern, speed edits, manual selection, and Adjust.

## Adjust and title

The large RGBWings title includes a dot that is green when connected and gray otherwise; the duplicate small device heading
is removed. Adjust sits between the bottom battery gauges. Its sheet enters
mapping mode with White and index 0, provides hold-to-repeat +/- controls and
White/Red/Green/Blue squares, and shows the acknowledged pixel index. Limits come
from the controller's reported pixel count. Done restores the underlying pattern
and closes only after confirmation. Swiping dismissal is disabled to ensure the
exit command completes. A failed exit leaves the sheet open with an error.

Adjust places the color squares above the number selector. Its index uses a
stable-width monospaced label, and repeated commands do not insert an Updating
indicator or dim Done. Done may queue an exit behind the current command; further
index/color changes stop while closing. Battery labels show only percent (or an
unavailable dash); left/right identification remains in accessibility labels.

The Brightness label adds `(limited to x%)` when the controller reports current
limiting. The slider continues to show requested brightness. The app also accepts legacy
18-, 19-, 25-, 27- and 29-byte State. Current firmware
sends 38 bytes, including the selected pattern color, both five-minute current averages, independent current ceilings, and Cycle Selected cycling state. Active limiting appears below the heading at the upper left.
