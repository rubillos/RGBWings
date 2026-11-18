# RGBWings-Sim

A single-window macOS simulator for both RGBW wings. Open
`RGBWings-Sim.xcodeproj` and run the `RGBWings-Sim` scheme (macOS 27 or newer).

- Select any of the 37 patterns in the popup. Unmodified arrow keys step through
  the catalog, wrapping at either end.
- Motion patterns add Lean and Twist sliders, a Center button, and Step and Stomp buttons. Lean raises one wing and lowers the other. Twist holds an angular velocity until centered. Step and Stomp inject short impacts.
- Rainbow is selected on first launch; the selected pattern is restored across launches.
- Pattern changes fade the outgoing animation down for 0.3 seconds, then start
  the new animation and fade it up for 0.3 seconds, independently of speed.
- Brightness is global and starts at 100% on each launch. Speed is remembered per pattern,
  ranges from 10–200%, and is hidden for Off, Align, and Color.
- Breathe previews the default green and fades all the way to zero light each cycle.
- Falloff controls the distance light travels inward from each LED and is restored
  across launches (default 22).

The C++ bridge compiles `firmware/src/Patterns.cpp`, `RGBW_LED.cpp`, and the
`WingsState.h` engine directly. The LED count comes from the shared `WingStripConfig.h`.
Animation timing, subpixel drawing, mirroring, gamma correction, and W-channel
output therefore use the firmware implementations. BLE and hardware sensors are
not needed. Current limiting is not simulated.

Metal sums inward-facing, exponentially decaying light from each LED in linear
color space. A flood fill separates the outside background from enclosed white
areas of the wing artwork. Black areas remain opaque; white interior areas
transmit light, and the exterior is clipped. The right wing mirrors the artwork
while retaining the firmware's logical LED indexing. The smooth upper strip
follows the artwork's outer edge; the feathered edge uses the firmware's
estimated vertices interpolated within each lit edge by its installed pixel count. Positions and light
spread are visual approximations, not a calibrated optical simulation.

The app icon uses the iOS app artwork, resized for the standard macOS icon sizes.

The bundled artwork in `Assets.xcassets/WingOutline.imageset` is a copy of
`graphics/wing-outline.png`; update the copy when changing the source artwork.
The Metal shader is bundled as text and compiled at runtime, so the optional
Xcode Metal Toolchain download is not required.

From the repository root:

```sh
xcodebuild -project macos/RGBWings-Sim.xcodeproj \
  -scheme RGBWings-Sim -destination 'platform=macOS' \
  -derivedDataPath /tmp/RGBWings-Sim-DerivedData CODE_SIGNING_ALLOWED=NO build
open /tmp/RGBWings-Sim-DerivedData/Build/Products/Debug/RGBWings-Sim.app
```

Host bridge checks cover every pattern, mirrored output, RGBW white conversion,
brightness, breathing-cycle darkness and speed scaling, Off, Flash startup timing, and measured tip coordinates:

```sh
c++ -std=c++20 -Wall -Wextra -fsanitize=address,undefined \
  macos/RGBWings-Sim/SimulatorBridge.cpp macos/tests/test_bridge.cpp \
  -o /tmp/rgbw-sim-bridge-test
/tmp/rgbw-sim-bridge-test
```
