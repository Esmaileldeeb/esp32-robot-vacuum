<p align="center">
  <img src="assets/console.webp" alt="Wi-Fi console showing the ultrasonic radar, sensor status and motor power" width="100%">
</p>

<p align="center"><sub>The console running with its built-in demo data.</sub></p>

# ESP32 robot vacuum

Firmware and a Wi-Fi console for a small two-wheel robot vacuum built on an ESP32. It finds its way around a room with four ultrasonic sensors, stops when it is lifted, and can be driven, tuned and calibrated from a phone. It needs no internet connection, no app and no extra Arduino libraries.

> **Status:** in development. The firmware (v2.4) builds on ESP32 Arduino core 2.0.17 and 3.0.7. The suction fan and flame sensors are supported but **switched off by default**; see [Options](#options).

## Features

- **Two navigation modes:** *bounce* turns toward the most open space, and *zigzag* sweeps the room in lanes
- **Obstacle handling:** slows down, stops, backs up, remembers headings that were just blocked, and escapes when it gets trapped
- **Lift detection:** cuts the motors when both floor sensors lose the ground, and resumes once it is back down
- **Wi-Fi console:** live radar, sensor and motor readings, manual driving and calibration, served by the robot itself
- **Separate cores:** the web server runs on one core, and safety and navigation on the other
- **Saved calibration:** distances, turns and wheel trim are set over serial or Wi-Fi and stored in flash
- **Non-blocking control loop** with interrupt-timed ultrasonic readings and a median filter

## Hardware

<img src="assets/robot-layout.svg" alt="Top view of the robot with its sensors labelled" width="70%">

| Qty | Part | Notes |
|:-:|:--|:--|
| 1 | ESP32 DevKit V1 (38-pin) | Arduino board "ESP32 Dev Module" |
| 1 | L298N motor driver | ENA and ENB jumpers stay **on** |
| 2 | TT gear motors with wheels | No encoders, so moves are timed |
| 4 | HC-SR04 ultrasonic sensors | Front, left, right, rear |
| 2 | IR sensors with digital output | Face down, for lift detection |
| 1 | LDR module with analog output | Reports light level only |
| 4 sets | 1 kΩ and 2 kΩ resistors | One voltage divider per ECHO line |
| 1 | 2S 18650 pack (7.4 V) and switch | |
| 2 | Flame sensor modules | Optional, off by default |
| 1 | Fan, logic-level MOSFET, flyback diode | Optional, off by default |

## Wiring

| Part | Signal | ESP32 GPIO |
|:--|:--|:--|
| L298N, right wheel | IN1 / IN2 | 25 / 26 |
| L298N, left wheel | IN3 / IN4 | 27 / 14 |
| Front HC-SR04 | TRIG / ECHO | 4 / 36 |
| Left HC-SR04 | TRIG / ECHO | 16 / 35 |
| Right HC-SR04 | TRIG / ECHO | 17 / 34 |
| Rear HC-SR04 | TRIG / ECHO | 23 / 39 |
| IR lift, left / right | DO | 13 / 18 |
| Flame 1 / 2 | DO | 19 / 32 |
| LDR | AO | 33 |
| Fan MOSFET | Gate | 21 |
| Status LED | On board | 2 |

> [!IMPORTANT]
> The HC-SR04 ECHO pin outputs 5 V and the ESP32 is a 3.3 V part. Put a 1 kΩ / 2 kΩ divider on **every** ECHO line, and connect all grounds together.

```text
2S 18650 (7.4 V) ── switch ──┬── L298N +12V
                             └── fan + (optional)
L298N 5V (jumper on) ────────┬── ESP32 VIN
                             └── 4 × HC-SR04 VCC
ESP32 3V3 ───────────────────── IR, flame and LDR modules

ECHO ── 1 kΩ ──┬── ESP32 GPIO
              2 kΩ
               └── GND
```

The L298N's 5 V regulator is weak. If the ESP32 resets when the motors start, use a separate 5 V buck converter and add 470–1000 µF on the 5 V rail.

## Setup

1. Install the [Arduino IDE](https://www.arduino.cc/en/software) and add the [ESP32 board package](https://docs.espressif.com/projects/arduino-esp32/en/latest/installing.html).
2. Clone this repository:

   ```bash
   git clone https://github.com/Esmaileldeeb/esp32-robot-vacuum.git
   ```

3. Open `ESP32_Robot_Vacuum_v2/ESP32_Robot_Vacuum_v2.ino`.
4. Change `AP_PASS`, the Wi-Fi password, in section 2 of the sketch.
5. Choose **ESP32 Dev Module** and upload.

If the upload cannot connect, hold **BOOT** as it starts.

## Usage

Put the robot on the floor and switch it on. It learns the floor level in the first second, waits 5 seconds, then starts moving.

**From a phone:** join the `RobotVacuum` Wi-Fi network and open <http://192.168.4.1>. The default password is `vacuum123`. If the page can't reach the robot, it shows demo data.

**From the Serial Monitor:** use 115200 baud with the line ending set to **Newline**.

| Command | Action |
|:--|:--|
| `h` | List every command |
| `p` | Pause or resume |
| `m` | Switch between bounce and zigzag |
| `s` | Detailed status |
| `t` | Test each wheel in turn (pause first) |
| `cal`, `save`, `defaults` | Show, store or reset calibration |

**Calibrate before judging how it drives.** Without encoders, every distance and turn is timed, so the default numbers are only estimates. Follow [docs/calibration.md](docs/calibration.md), and see [docs/troubleshooting.md](docs/troubleshooting.md) if something misbehaves.

### Options

These are constants in section 2 of the sketch:

| Constant | Default | Meaning |
|:--|:--|:--|
| `DEFAULT_MODE` | `MODE_BOUNCE` | Navigation mode at power-up |
| `FAN_ENABLED` | `false` | Set to `true` once a fan is fitted |
| `FLAME_ENABLED` | `false` | Set to `true` to stop the robot when a flame is seen |
| `LIFT_REQUIRES_BOTH` | `true` | Set to `false` to stop when *either* floor sensor loses the ground |
| `MOTORS_SWAPPED` | `true` | Change if the wheel test moves the wrong side |

> [!WARNING]
> With the default settings the robot does **not** detect stair edges or flames. Keep it away from drops, and do not treat it as a safety device.

## Project structure

```text
.
├── ESP32_Robot_Vacuum_v2/
│   ├── ESP32_Robot_Vacuum_v2.ino   Firmware
│   ├── dashboard.html              Console page (edit this one)
│   └── dashboard_html.h            Console page embedded for the ESP32
├── docs/                           Calibration and troubleshooting
├── tools/embed_dashboard.py        Rebuilds dashboard_html.h
└── assets/                         README images
```

After editing `dashboard.html`, run `python3 tools/embed_dashboard.py` and upload again.

<!-- TODO: add assets/robot.jpg, a photo or short clip of the real robot -->
<!-- TODO: add a Roadmap section when you have planned work to list -->

## License

[MIT](LICENSE)

## Credits

Built with the [Arduino core for ESP32](https://github.com/espressif/arduino-esp32) by Espressif.
