# RGBW Wings Development Instructions

## Project
Two 3D-printed wings with addressable RGBW LEDs,
controlled by an ESP32-S3 and an iPhone app.

## Development Timeline
1. Get the ESP32 advertising a custom BLE service.
2. Verify it using nRF Connect on the iPhone.
3. Create a minimal SwiftUI application that scans and connects.
4. Implement one command, such as toggling an LED.
5. Add ESP32 state notifications so the app reflects physical state changes.
6. Add reconnect behavior, security, and protocol versioning.

## Hardware Architecture
The file firmware/src/hardware-defs.h specifies the pins and i2c addresses of the various modules.

### Overview
The project consists of two detachable, 3D-printed wings with individually addressable RGBW LEDs around their perimeters. A central panel houses the ESP32-S3 controller, two batteries, charging electronics, voltage regulators, and battery monitoring circuitry.

The ESP32-S3 generates all LED animations locally. An iPhone app communicates with the controller over Bluetooth Low Energy (BLE) to select patterns, adjust brightness and animation speed, and monitor battery charge levels.

### Microcontroller
- Adafruit QT Py ESP32-S3 4MB Flash, 2MB PSRAM, running the Arduino framework, built with PlatformIO.
- Controls both LED strips independently.
- Uses BLE to communicate with the iPhone.
- LED animations continue independently of the BLE connection.
- Existing custom subpixel-based RGBW drawing code will be integrated with FastLED.

### LED Strips
- Two SK6812 RGBW LED strips @ 144 LEDs per meter will be used.
- There will be approximately 2m of LEDs per wing.
- A custom drawing library will be used which includes sub-pixel drawing precision.
- The ESP32's RMT driver will be used with DMA, one strip after another.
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

### Power System
- Two independent rechargeable batteries, housed in the central panel.
- The batteries are Adafruit Lithium Ion Battery Pack - 3.7V 6600mAh
- Two Pololu U3V70F5 step-up voltage regulators provide regulated 5V power.
- Each regulator has an enable input controlled by a physical switch.
- Two USB-C powered charging modules with max 1A output will charge the batteries.
- The wings will not be operated while charging.
- The regulator enable switches provide physical power control independent of firmware.

### Battery Monitoring
- Two MAX17048 fuel-gauge ICs monitor the batteries independently.
- One MAX17048 uses an I2C address-changing interface so both fuel gauges can share the ESP32-S3's I2C bus.
- Battery state-of-charge values are reported to the iPhone through BLE.
- The iPhone displays the charge level of each battery separately.

### Sensors
- An Adafruit LSM6DSOX accelerometer/gyro will provide motion information.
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

### Firmware Design Considerations
- Use hardware-supported LED output, preferably ESP32-S3 RMT, or the new LCD_I80 based code, plus DMA, to minimize CPU overhead.
- Avoid blocking animation routines so BLE communication remains responsive.
- Support RGBW color handling throughout the rendering pipeline.
- Preserve fractional/subpixel positioning and blending in the existing custom drawing code.
- Support synchronized and independent animation behavior between wings.
- Keep battery monitoring independent of animation rendering.
- Report current pattern, brightness, speed, and both battery charge levels through BLE.
- Maintain animation operation if the iPhone disconnects.

### Hardware Details Still to Be Finalized
- Physical connector type and pinout between wings and central panel.
- Charging input connector and power distribution wiring.
- Whether synchronized wing output uses separate RMT channels or shared hardware output.

## Firmware
- Arduino framework
- PlatformIO build system
- C++
- NimBLE-Arduino for Bluetooth LE
- ESP32 generates all LED animations locally

## Pattern List
- Rainbow - the colors slowly rotate around <This is the initial state on startup>
- (Rainbow should use a list of colors and then fade between them, smoothly fading from the last color to the first)
- White - the brightness slowly "breathes"
- Red - the brightness slowly "breathes"
- Green - the brightness slowly "breathes"
- Wave - A gentle wave travels fro mtop to bottom
- Fire - flaming from the bottom up. (Not Mirrored)
-  The flames should go "up" from all 4 ends of the strips.
-  The flame color should go from red up to some oraneg and even occasional yellow or white.
- Campfire - Adapt Mark Kriegsman's FastLED Fire2012 fire simulation.
-  Four independent fires should be run, one from each end of each strip.
- Sparkles - flashes of soft edged spots appearing and then fading away. (Not Mirrored)
- Flash - A bright white flash randomly (between 0.3s and 1s) travels down both edges of the wing. The flash stays full brightness.
- Zig Zag - Separatel on each wing, a bright randomly colored dot appears somewhere between 25% and 75% of the length with a quick velocity in a random direction. At a random time between 0.2 and 0.5 seconds it reverse direction.
-  The speed should be very fast.
-  Once the dot has left the wing, the cycle repeats.
- Flap - Treat the strip as if it were arranged in a circle with the start and end at one side.
-  Project a horizontal band of color across this circle, starting at the top and moving to the bottom. Then repeat.
- Off
- Note: whether a pettern is mirrored or not is a pattern property, not changeable by the user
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
- When not connected it shows a BLE scanner, allowing the Wings to be selected.
- When connected the screen is split 2/3 top, 1/3 bottom.
- The top portion shows a list of all of the patterns available.
- The bottom portion has a brightness slider and a speed slider.
- The brightness slider's position is maintained globally.
- The speed slider's position is maintained per pattern, and ranges from 10% to 200%
- The text on the screen should not flicker when commands are sent to the device.
- In the very bottom corners should be the left and right battery indicators: a horizontal gray battery outline with a white bar graph inside indicating battery level.
- Do not show "Left" or "Right" in the labels.
- The battery level should turn yellow below 30% and red below 10%
- Each battery level should be 1/4 the width of the screen.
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

## Test Device
- A hoysund 2.8 inch ESP32-S3 + Display will be used for testing
- The display should show the current pattern, brightness, and speed
- The device should advertise it's pattern list
- The device should respond to requests from the iOS app
- The test device firmware should be kept up to date with the main firmware
- In the lower portion of the screen (where the synchronized and battery message was), add an LED visualizer
- It should have two strips of 144 2wx8h rectangles showing the pattern results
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