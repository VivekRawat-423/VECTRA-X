# HX717 HOTAS: force-stick USB joystick firmware

Firmware for a **Raspberry Pi Pico** that turns two load cells (read by two **HX717** ADCs) into the X and Y axes of a
force-sensing ("non-moving") joystick, and adds three pots, 13 buttons and a rotary encoder. It shows up on the PC as a
standard USB HID joystick, so there are no drivers to install. A small OLED and a USB serial console help you tune it.

Built on FreeRTOS and the [arduino-pico](https://github.com/earlephilhower/arduino-pico) core, using PlatformIO.

![status](https://img.shields.io/badge/status-beta-orange)
![platform](https://img.shields.io/badge/board-Raspberry%20Pi%20Pico%20(RP2040)-green)
![framework](https://img.shields.io/badge/framework-Arduino%20%2B%20FreeRTOS-blue)

> **Beta firmware.** The core features work, but it has had limited testing on real hardware. Expect rough edges, and
> please read [Known limitations](#known-limitations-beta) before relying on it. Bug reports are very welcome.

---

## Features

- **Two force axes (X, Y)** from HX717 load-cell ADCs, sampled at about 320 Hz per axis, smoothed, with adjustable
  full-scale, deadzone, expo curve and invert.
- **Three pot axes:** Z, Zrotate and sliderLeft on the Pico's ADC pins, with **adjustable end points** learned by
  sweeping the pot, so any pot works.
- **13 buttons + rotary encoder.** Encoder turns become buttons 21 (clockwise) and 22 (counter-clockwise).
- **USB HID at 1 kHz.** One report per millisecond, centre = 512, range 1..1023.
- **Setup without a computer.** Hold the SETUP button and press another button to tare, calibrate, change settings and
  save to flash. Every action gives feedback on the OLED and the on-board LED.
- **OLED display (128x64).** Four pages: live force bars, input checker, system stats, settings.
- **USB serial console** for tuning and diagnostics.
- **Sensor safety.** A dead, unplugged or overloaded load cell makes that axis output centre instead of holding its last
  value. Tare waits for a still stick. Saved settings are range-checked. There is a safe mode for recovery.
- **Every feature can be switched off** in one config file (code is not compiled in, so it costs no CPU time).

---

## Hardware

| Part | Notes |
|---|---|
| Raspberry Pi Pico | RP2040. Pico W untested. |
| 2x HX717 boards | One per force axis. Wired for channel A, gain 128. |
| 2x load cells | Strain-gauge type. Set `LOAD_CELL_MV_PER_V` and `LOAD_CELL_RATED_KG` in `config.h` if you want kg on the OLED. |
| 3x potentiometers | Any value, around 10 kΩ is typical. A 0.1 µF capacitor from each wiper to AGND is recommended. |
| Up to 13 push buttons + 1 SETUP button | Each wired between a GPIO and GND (internal pull-ups are used). |
| Rotary encoder | Common pin to GND. Its push switch is button 13. |
| 128x64 I2C OLED | SSD1306 by default, SH1106 supported (see below). Optional. |

### Default pin map

| Function | Pin(s) |
|---|---|
| HX717 X | DOUT GP2, PD_SCK GP3 |
| HX717 Y | DOUT GP4, PD_SCK GP5 |
| Encoder | A GP6, B GP7 |
| Buttons 1-12 | GP8 to GP19 |
| Button 13 (encoder push) | GP20 |
| SETUP button | GP22 (never sent to the game) |
| Pots | GP26 = Z, GP27 = Zrotate, GP28 = sliderLeft (pot ends to 3V3(OUT) and AGND) |
| OLED | SDA GP0, SCL GP1, VCC 3V3(OUT), GND |
| Free | GP21 |

All pins can be changed in `src/config.h`.

### Wiring tips

- Power the pots from **3V3(OUT)** and use **AGND** for the low end. This gives the cleanest ADC readings.
- Keep HX717 wiring short and away from the USB cable and the buttons' wiring.
- The OLED defaults to SSD1306. For an SH1106 display (many 1.3" modules), edit `lib/OledDisplay/src/OledDisplay.h`:
  comment out `#define OLED_SSD1306` and uncomment `//#define OLED_SH1106`.

---

## Build and flash

You need [PlatformIO](https://platformio.org/) (VS Code extension or CLI).

```bash
git clone https://github.com/VivekRawat-423/VECTRA-X-Custom-Force-Sensing-Haptic-HOTAS-Controller.git
cd VECTRA X Custom Force Sensing Haptic HOTAS Controller

pio run -t upload      # build and flash (first build downloads the toolchain and the U8g2 library)
pio device monitor     # serial console, only if ENABLE_SERIAL_DEBUG is on
```

If the upload does not start, hold **BOOTSEL** while plugging in the Pico, then run the upload again.

The project uses the `earlephilhower` core with FreeRTOS enabled (see `platformio.ini`).

---

## First-time setup

1. **Plug it in and leave the stick untouched.** It tares automatically on power-up. Both force axes output centre until
   the tare finishes (about half a second).
2. **Tare** any time with SETUP + 1.
3. **Calibrate the force range.** Push the stick as hard as you want to count as 100%, hold it, then press SETUP + 2.
   The axis you pushed harder is calibrated.
4. Adjust **invert** (SETUP + 3 or 4), **expo** (5/6) and **deadzone** (7/8) to taste.
5. **Pot end points:** hold SETUP and press 13, move all three pots over their full travel, then hold SETUP and press 13
   again to apply.
6. **Save** with SETUP + 9. Without this step everything is lost at the next power-off.

---

## Setup menu (hold SETUP, then press)

| Button | Action |
|---|---|
| 1 | Tare (zero both force axes) |
| 2 | Calibrate full-scale (push an axis fully first) |
| 3 / 4 | Invert X / Y |
| 5 / 6 | Expo up / down |
| 7 / 8 | Deadzone up / down |
| 9 | **Save** to flash |
| 10 | Reset all settings to the `config.h` defaults (not saved until you press 9) |
| 11 | Reset the peak-force readout |
| 12 | Next OLED page |
| 13 | Pot end points: press once to start, sweep each pot, press again to apply |

While SETUP is held, no button reaches the game. Buttons stay hidden until released, so a combo never leaks through.

**On-board LED:** on while SETUP is held. 1 blink = done, 2 = calibrated or reset, 3 = saved, 1 long blink = failed.

**Pot end-point message:** `ENDS Z+ R+ S+`, where `+` means new ends set, `-` means that pot barely moved (old ends kept) and
`o` means that pot is disabled.

---

## OLED pages

| Page | Shows |
|---|---|
| 1 FORCE | Live bars and peak force for each axis (kg is approximate) |
| 2 INPUTS | Button, encoder and pot checker. Shows raw min-max for each pot while learning end points |
| 3 SYSTEM | USB report rate, ADC rate, estimated CPU load, which core each task runs on |
| 4 SETTINGS | Full-scale, deadzone, expo, invert |

The header shows `SETUP` while the setup button is held and `CAL` while pot end points are being learned. Sensor warnings
appear in a bar at the bottom.

---

## Serial console (115200 baud)

Needs `ENABLE_SERIAL_DEBUG`. It prints live axis values and accepts single-key commands:

| Key | Action |
|---|---|
| `1` to `4` | Select axis |
| `t` | Tare all axes |
| `m` | Set full-scale from the current push |
| `i` | Invert selected axis |
| `+` / `-` | Expo up / down |
| `D` / `d` | Deadzone up / down |
| `e` | Pot end points: send once to start, sweep the pots, send again to apply |
| `E` | Reset pot end points to the `config.h` values |

The console cannot save. Use SETUP + 9 on the stick.

---

## Configuration

Everything you are likely to change is in **`src/config.h`**:

- **Feature switches.** Comment out an `#define ENABLE_...` line to remove that feature entirely:
  `SERIAL_DEBUG`, `OLED`, `SETTINGS_SAVE`, `BUTTONS`, `ENCODER`, `POT_Z`, `POT_ZR`, `POT_SL`, `CORE_PINNING`.
- **`BUTTON_ENABLE_MASK`** turns individual buttons off.
- **Pins**, encoder direction and button numbers, pot invert and default end points.
- **Stick defaults:** full-scale, deadzone, expo, invert.
- **Sensor safety limits** (see below).
- **Load-cell data** for the kg display, and OLED speed.
- **Core assignment** for each task.

A disabled pot is reported as centred (512), never as 0.

---

## Sensor safety

- **Dead, unplugged or overloaded load cell.** That axis outputs centre (512) instead of holding its last value. The OLED shows
  `X NOSIG` (no signal), `X OVLD` (ADC saturated) or `X STUCK` (value frozen), and the console prints it too. It recovers by itself
  when the signal returns. Limits: `LOAD_CELL_STALE_MS`, `LOAD_CELL_STUCK_SAMPLES`.
- **Tare needs a still stick.** If readings move more than `TARE_MAX_SPREAD` during the tare window, it repeats (OLED:
  `TARE: keep stick still`). After `TARE_MAX_RETRIES` windows it is accepted anyway, so the stick can never stay dead.
- **Calibration is refused** while a sensor has a fault.
- **Settings are range-checked** on load and on change: full-scale 1000..8388607, deadzone 0..0.3, expo 0..1.
  Invalid values (including NaN) become the defaults.
- **Safe mode.** Hold the SETUP button while plugging in. Saved settings are not loaded and defaults are used. The LED blinks
  3 times and the OLED shows `SAFE MODE`. Fix the settings, then press SETUP + 9 to overwrite the bad saved data.

---

## USB report layout

| HID input | Source |
|---|---|
| X | Force axis X |
| Y | Force axis Y |
| Z | Pot on GP26 |
| Zrotate | Pot on GP27 |
| sliderLeft | Pot on GP28 |
| Buttons 1 to 13 | Physical buttons 1 to 13 |
| Buttons 21 / 22 | Encoder clockwise / counter-clockwise |

Axes range from 1 to 1023 with 512 as centre. The USB poll interval is requested at 1 ms.

---

## How it works

Task layout when `ENABLE_CORE_PINNING` is on (the default):

| Task | Priority | Core | Job |
|---|---|---|---|
| `hx717_x`, `hx717_y` | 3 | 1 | Wake on the HX717 DOUT interrupt, read, filter, tare, watch for faults |
| `hid` | 2 | 1 | Read buttons, encoder and pots, run the setup menu, send the USB report every 1 ms |
| `oled` | 1 | 0 | Draw the display |
| `console` | 1 | 0 | Serial console |

Core 0 also runs `setup()`, `loop()` and the USB stack. If USB misbehaves, set `CORE_HID` to 0 in `config.h`. The OLED SYSTEM
page shows the cores in use, for example `Core X1 Y1 H1 O0`.

### Project layout

```
src/
  main.cpp            wiring of everything, output task
  config.h            the file you edit
lib/
  HX717/              low-level ADC driver
  LoadCellTask/       per-axis task: sampling, filter, tare, fault detection
  ForceAxis/          force counts to joystick value (deadzone, expo, invert)
  PotInput/           ADC pot with learnable end points
  ButtonInput/        debounced buttons
  EncoderInput/       rotary encoder to button pulses
  SetupMenu/          SETUP-button menu
  SettingsStore/      save and load in flash, with checksum
  OledDisplay/        OLED task and page renderer
  SerialConsole/      serial commands and live output
  Telemetry/          live values shared between tasks
  CoreTask/           helpers for pinning tasks to cores
```

---

## Known limitations (beta)

- Limited testing on real hardware. Please report what you find.
- The default sensor-safety thresholds (especially `TARE_MAX_SPREAD`) are estimates. If the OLED shows
  `TARE: keep stick still` while the stick really is still, raise the value. Set it to 0 to turn the check off.
- A floating HX717 data line that returns random noise is not detected. Only no-signal, saturated and frozen values are.
- Settings saved by an earlier firmware still load, but pot end points are only stored from this version on.
- Saving to flash pauses the firmware for a few tens of milliseconds. Do it while the stick is idle.
- Only Raspberry Pi Pico (RP2040) has been considered. Other boards are untested.

## Troubleshooting

| Symptom | Check |
|---|---|
| Axis stuck at centre | OLED bottom bar or console for `NOSIG` / `OVLD` / `STUCK`. Check HX717 wiring, power and DOUT pin. |
| `TARE: keep stick still` never goes away | Stick is moving or vibrating. Raise `TARE_MAX_SPREAD`. |
| Stick behaves strangely after saving settings | Replug while holding SETUP (safe mode), fix the values, save again. |
| Pot does not reach 0 or 1023 | Redo the pot end points: SETUP + 13, sweep, SETUP + 13, then SETUP + 9. |
| Pot value jumps around | Add the 0.1 µF capacitor on the wiper. Check the 3V3 / AGND wiring. |
| OLED blank or garbled | Try the other controller (SSD1306 vs SH1106) in `OledDisplay.h`. Check SDA = GP0, SCL = GP1. |
| Joystick drops out or stutters | Set `CORE_HID` to 0 in `config.h`. |
| Axis direction wrong | SETUP + 3 or 4, or change the default in `config.h`. |

---

## Contributing

Issues and pull requests are welcome. When reporting a bug, please include your `config.h` changes, what the OLED SYSTEM page
shows, and any console output.

