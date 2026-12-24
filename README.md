[![arduino-library-badge](https://www.ardu-badge.com/badge/AVARemote.svg?)](https://www.ardu-badge.com/AVARemote) ![version](https://img.shields.io/github/v/tag/Reefwing-Software/Reefwing-AVARemote) ![license](https://img.shields.io/badge/license-MIT-green) ![release](https://img.shields.io/github/release-date/Reefwing-Software/Reefwing-AVARemote?color="red") ![open source](https://badgen.net/badge/open/source/blue?icon=github)

# Reefwing AVA Remote

The Reefwing AVA Remote library lets an Arduino robot be driven over Bluetooth Low Energy by the
[AVA BLE Remote](https://apps.apple.com/au/app/ava-ble-remote/id1073023233) app for iPhone, iPad and Apple
Watch. It has a sketch for each kind of board, and both sketches run the same protocol code,
`src/ava_protocol.c`.

The robot drives forward, back, left and right at a speed set from the app, and runs up to ten tasks of its
own, such as Patrol. A failsafe stops the motors if the app goes silent while the robot is moving.

The library can be downloaded using the Arduino IDE Library Manager, or directly from the
[Reefwing GitHub Repository](https://github.com/Reefwing-Software/Reefwing-AVARemote).

## Which app version

- **AVA BLE Remote 2.0** is on the App Store now, and needs iOS 26, iPadOS 26 or watchOS 26. It connects to
  every board below and adds the failsafe, smooth steering, sliding sideways, charts of the robot's readings
  and custom commands. The sections of this page about those describe 2.0.
- **AVA BLE Remote 1.5** is the version it replaced, and is still on devices that have not updated. It
  connects to the DFRobot Bluno and Romeo BLE. The SerialRobot sketch accepts every command it sends: the
  four directions, the speed keys and slider, and the tasks.

2.0 also brings these to any robot running one of this library's sketches:

- **iPad.** The robot, its charts and its messages on one screen.
- **Apple Watch.** Hold a direction to drive and turn the Digital Crown for speed. The watch connects
  straight to the robot.
- **Home Screen widget, Live Activity, Control Center and Siri.** Run a task or stop the robot without
  opening the app.
- **Several robots.** Each is saved with its own name, key map, tasks and commands.
- **A demo robot.** Try the whole app before any board is wired.

## Boards

| Board | Sketch | Bluetooth | Tested on the board |
| --- | --- | --- | --- |
| DFRobot Bluno, Romeo BLE | SerialRobot | Built in | Yes, on a Bluno |
| UNO or Nano with an HM-10 module (Jaycar XC4382) | SerialRobot, with `USE_HM10` set to 1 | Module on pins 10 and 11 | Yes, on an UNO |
| Arduino UNO R4 WiFi, Nano 33 BLE Rev2 | BluetoothRobot | Built in. Needs the ArduinoBLE library | Yes, on both |
| Seeed XIAO ESP32S3 | BluetoothRobot | Built in. Fit the antenna. Works with ESP32 board package 3 or 4 | Yes |
| Raspberry Pi Pico 2 W | BluetoothRobot | Built in. Needs a board package and a menu setting, below | Yes |
| Acebott ESP32 car, such as the QD001 | BluetoothRobot, with `USE_ACEBOTT_CAR` set to 1 | Built in. See below | Yes, on a QD001 |

Every row compiles, and has been tested with AVA BLE Remote 2.0 on the board named.

## Version History

 - Version 2.0.0 is the first release in the Arduino Library Manager. It is numbered to match AVA BLE
   Remote 2.0.

## Install

1. In the Arduino IDE, open Tools > Manage Libraries, search for AVARemote and install it.
2. Open File > Examples > AVARemote and choose the sketch for your board from the table above.
3. Set the motor pins at the top of the sketch to match your motor driver, and upload.

No motors are needed to try it. The built-in LED is on while the robot is told to move.

**With motors connected, keep the wheels off the ground until Stop and the failsafe have been tested.**

## Raspberry Pi Pico 2 W

1. In the Arduino IDE's Settings, add this to "Additional boards manager URLs":
   `https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json`
2. In the Boards Manager, install "Raspberry Pi Pico/RP2040/RP2350" by Earle F. Philhower, III.
3. Choose Tools > Board > Raspberry Pi Pico 2W, then Tools > IP/Bluetooth Stack > "IPv4 + Bluetooth". Without
   that option the sketch does not compile.

A Pico 2 without the W has no Bluetooth. Give it an HM-10 module and use SerialRobot instead.

## Acebott ESP32 car

For Acebott cars built on the ESP32 Car Shield, such as the QD001 with its four mecanum wheels.

1. Open BluetoothRobot and change `USE_ACEBOTT_CAR` to 1. There are no motor pins to set.
2. Choose Tools > Board > ESP32 Dev Module, and upload. This replaces the program the car came with, which
   Acebott's own tutorial download can put back.
3. Put the car on a stand, wheels off the ground, for the first test.

The stick and arrow buttons drive it like any four-wheel-drive car: both left wheels together and both right
wheels together. Because the sketch tells the app that the car can slide, the Drive tab also shows Slide left
and Slide right, which move it sideways without turning.

The two headlights, on pins 2 and 12, are on while the car is told to move. The sketch also adds a task, Blink
Headlights, which blinks them in turn until you choose it again. It appears in the app's Tasks list after the
first command you send, and the app remembers it from then on.

To add a task of your own to any sketch, give it a number from 0 to 9 in `startTask`, and name it after
`ava_init` so that the app lists it:

```cpp
ava_name_task(&robot, 7, "Dance");
```

If something moves the wrong way, the fix is in `AVAAcebottMotors` in `AVARemote.h`:

- It slides the opposite way: swap `SLIDE_LEFT` and `SLIDE_RIGHT`.
- It turns or creeps forward instead of sliding: the mecanum wheels are on the wrong corners. Seen from above,
  their rollers should form an X.
- It steers with its front and back wheels instead of its left and right: the shield pairs its two speed pins
  differently from what the class assumes.

## HM-10 wiring

| Module | Arduino UNO |
| --- | --- |
| VCC | 5V |
| GND | GND |
| TXD | 10 |
| RXD | 11 |

The sketch expects 9600 baud. If the app connects but the robot does nothing, the module is probably set to
another speed: change `BLUETOOTH_BAUD` to match.

## Motor pins

Each motor needs a direction pin and a speed (PWM) pin.

| Board | Left direction, speed | Right direction, speed |
| --- | --- | --- |
| XIAO ESP32S3 | D0, D1 | D2, D3 |
| Pico 2 W | GP4, GP5 | GP7, GP6 |
| Acebott ESP32 car | Fixed by its shield | Fixed by its shield |
| Everything else | 4, 5 | 7, 6 |

Only the UNO, Bluno, Romeo BLE and UNO R4 WiFi use 5 V pins. The others use 3.3 V, so check that the motor
driver accepts it, and never feed 5 V into their pins.

## Readings

A robot can report numbers for the app to chart under Console, Data. Call `avaReport` with a name, a value
and, if you like, a unit:

```cpp
static unsigned long lastReport = 0;
if (millis() - lastReport >= 1000) {
  lastReport = millis();
  avaReport(robot, "battery", analogRead(A0) * 0.0049, "V");
}
```

That sends the line `$battery=7.40V`. Any sketch can print such a line itself.

- A name is up to 20 characters with no spaces. `ava`, `speed`, `slide`, `task` and `stop` are taken.
- The app charts the first eight names a robot uses.
- Report each reading a few times a second at most. An HM-10 carries under a thousand characters a second,
  and the robot's replies share it.
- Never wait in `loop()` with `delay()`. The failsafe is checked there.

## Custom commands

The app's Tasks tab has a Commands list, where each button sends text or bytes of your choosing. Any byte
that is not an AVA command reaches the sketch's `customCommand` function, one byte at a time:

```cpp
void customCommand(void *, uint8_t byte) {
  if (byte == 'h') {
    tone(8, 880, 200);
    reply(nullptr, "Beep!\r\n");
  }
}
```

AVA uses the digits, `f b l r s t w x y z`, and `! ~ @ #`, so pick other letters or bytes. AVA reads the
byte after `!` or `#`, and the two after `@`, as values, so leave those three (hex 21, 23 and 40) out of a
command of several bytes. A sketch with a `customCommand` function no longer replies "Unknown Command..."
to a byte it does not know, so reply from the function if you want one.

## Protocol

The commands are described at the top of [ava_protocol.h](src/ava_protocol.h). Everything AVA 1.5 sends
still works. The failsafe switches on only for an app that sends the "still here" signal, which 1.5 never
does.

## License

MIT. See [LICENSE.md](LICENSE.md).
