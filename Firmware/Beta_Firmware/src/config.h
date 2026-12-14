#pragma once
#include <stdint.h>

/* ============================================================================
   HOTAS CONFIGURATION - this is the file to edit.
   ============================================================================ */

// ---- FEATURE SWITCHES --------------------------------------------------------
// Comment a line out to remove that feature completely (code is skipped, no CPU use).

#define ENABLE_SERIAL_DEBUG    // serial console + status text over USB (uses CPU time)
#define ENABLE_OLED            // I2C OLED display, SDA = GP0, SCL = GP1
#define ENABLE_SETTINGS_SAVE   // allow saving / loading the calibration in flash
#define ENABLE_BUTTONS         // buttons and the SETUP button (needed for the setup menu)
#define ENABLE_ENCODER         // rotary encoder (turns become buttons 21 / 22)
#define ENABLE_POT_Z           // pot on GP26 -> Z axis
#define ENABLE_POT_ZR          // pot on GP27 -> Zrotate axis
#define ENABLE_POT_SL          // pot on GP28 -> sliderLeft axis
#define ENABLE_CORE_PINNING    // pin tasks to cores as set below (comment out: FreeRTOS picks any free core)

// Disabled pots are reported as centred (512), never as 0.

// ---- INDIVIDUAL BUTTONS ------------------------------------------------------
// One bit per button, bit 0 = button 1 ... bit 12 = button 13 (encoder push),
// bit 13 = SETUP button (keep this one on). 1 = enabled, 0 = disabled.
// Example: turn off buttons 5 and 6 -> clear bits 4 and 5 -> 0x3FCF
#define BUTTON_ENABLE_MASK 0x3FFFu

// ---- PINS --------------------------------------------------------------------
constexpr uint8_t X_DOUT = 2, X_SCK = 3;      // HX717 for the X axis
constexpr uint8_t Y_DOUT = 4, Y_SCK = 5;      // HX717 for the Y axis
constexpr uint8_t ENC_A  = 6, ENC_B  = 7;     // rotary encoder
constexpr uint8_t OLED_SDA = 0, OLED_SCL = 1; // must be an I2C0 pair

// Button pins, button 1 first. The last entry is the SETUP button.
static const uint8_t BUTTON_PINS[] = { 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19,  // buttons 1..12
                                       20,                                           // button 13 = encoder push
                                       22 };                                         // SETUP button
constexpr uint8_t SETUP_INDEX = 13;           // position of the SETUP button in BUTTON_PINS

// ---- ENCODER -----------------------------------------------------------------
constexpr bool     ENC_REVERSE  = false;      // swap clockwise / counter-clockwise
constexpr uint16_t ENC_PULSE_MS = 20;         // how long each turn "presses" its button
constexpr uint8_t  ENC_CW_BIT   = 20;         // joystick button 21
constexpr uint8_t  ENC_CCW_BIT  = 21;         // joystick button 22

// ---- POTS --------------------------------------------------------------------
constexpr bool POT_Z_INVERT  = false;
constexpr bool POT_ZR_INVERT = false;
constexpr bool POT_SL_INVERT = false;

// End points: raw 12-bit ADC readings (0..4095) at the two ends of each pot's travel.
// A small margin (40 / 4055) lets the output reach 0 and 1023. Easiest way to set them:
// hold SETUP, press button 13, sweep each pot end to end, press SETUP + button 13 again, then SETUP + 9 to save.
// The numbers below are used until you do that (and again after SETUP + 10 = reset to defaults).
constexpr uint16_t POT_Z_LO  = 40, POT_Z_HI  = 4055;
constexpr uint16_t POT_ZR_LO = 40, POT_ZR_HI = 4055;
constexpr uint16_t POT_SL_LO = 40, POT_SL_HI = 4055;

// ---- CORE ASSIGNMENT (RP2040 has core 0 and core 1) --------------------------------
// Used only when ENABLE_CORE_PINNING is defined. 0 = core 0, 1 = core 1, 255 = either core.
// Core 0 also runs setup(), loop() and the USB stack, so the time-critical tasks go to core 1
// and the display and console stay on core 0.
constexpr uint8_t CORE_ADC     = 1;     // hx717_x, hx717_y tasks (priority 3) and their DOUT interrupts
constexpr uint8_t CORE_HID     = 1;     // output task (priority 2). Set 0 if USB misbehaves (see manual)
constexpr uint8_t CORE_OLED    = 0;     // display task (priority 1)
constexpr uint8_t CORE_CONSOLE = 0;     // serial console task (priority 1)

// ---- STICK DEFAULTS (used until you calibrate / load saved settings) ----------
constexpr float DEFAULT_MAX_COUNTS = 500000.0f;  // raw counts = 100% deflection
constexpr float DEFAULT_DEADZONE   = 0.03f;      // 0..1
constexpr float DEFAULT_EXPO       = 0.30f;      // 0..1
constexpr bool  DEFAULT_INVERT_X   = false;
constexpr bool  DEFAULT_INVERT_Y   = false;

// ---- SENSOR SAFETY ---------------------------------------------------------------
// A dead / unplugged / overloaded load cell makes that axis output centre (and the OLED shows a warning)
// instead of holding its last value. Tare waits for the stick to be still.
constexpr uint32_t LOAD_CELL_STALE_MS      = 100;      // no new sample for this long = "NO SIGNAL"
constexpr uint32_t LOAD_CELL_STUCK_SAMPLES = 500;      // identical raw value this many times = "STUCK" (0 = off)
constexpr float    TARE_MAX_SPREAD         = 15000.0f; // raw counts the stick may move during a tare (0 = off)
constexpr uint8_t  TARE_MAX_RETRIES        = 12;       // tare windows (~0.4 s each) before accepting anyway

// ---- LOAD CELL (only used to show kg on the OLED) ------------------------------
constexpr float LOAD_CELL_RATED_KG = 10.0f;
constexpr float LOAD_CELL_MV_PER_V = 1.0f;       // CHECK your cell's datasheet (typ. 1.0 to 2.0 mV/V)
// With gain 128 and the ADC reference = excitation, rated load gives mV/V * 2147483.6 counts.
constexpr float COUNTS_PER_KG = LOAD_CELL_MV_PER_V * 2147483.6f / LOAD_CELL_RATED_KG;

// ---- OLED --------------------------------------------------------------------
constexpr uint32_t OLED_I2C_HZ     = 400000;
constexpr uint16_t OLED_REFRESH_MS = 200;        // 200 = 5 fps. Lower = smoother but more CPU

// ============================================================================
// Derived switches: used in the code as normal booleans. Do not edit below.
// ============================================================================
#ifdef ENABLE_BUTTONS
constexpr bool kButtons = true;
#else
constexpr bool kButtons = false;
#endif
#ifdef ENABLE_ENCODER
constexpr bool kEncoder = true;
#else
constexpr bool kEncoder = false;
#endif
#ifdef ENABLE_SETTINGS_SAVE
constexpr bool kSave = true;
#else
constexpr bool kSave = false;
#endif
#ifdef ENABLE_POT_Z
constexpr bool kPotZ = true;
#else
constexpr bool kPotZ = false;
#endif
#ifdef ENABLE_POT_ZR
constexpr bool kPotZR = true;
#else
constexpr bool kPotZR = false;
#endif
#ifdef ENABLE_POT_SL
constexpr bool kPotSL = true;
#else
constexpr bool kPotSL = false;
#endif
constexpr bool kPotOn[3] = { kPotZ, kPotZR, kPotSL };
#ifdef ENABLE_CORE_PINNING
constexpr uint8_t kCoreAdc = CORE_ADC, kCoreHid = CORE_HID, kCoreOled = CORE_OLED, kCoreConsole = CORE_CONSOLE;
#else
constexpr uint8_t kCoreAdc = 255, kCoreHid = 255, kCoreOled = 255, kCoreConsole = 255;
#endif
