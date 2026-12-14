/*
  HX717 force stick (X, Y) + pots + buttons + encoder + OLED -> USB joystick
  Raspberry Pi Pico, FreeRTOS, arduino-pico core

  All switches, pins and defaults are in config.h.

  Pin map (default):
    HX717 X : DOUT GP2,  PD_SCK GP3         HX717 Y : DOUT GP4,  PD_SCK GP5
    Encoder : A GP6, B GP7                  (common pin to GND)
    Buttons : GP8..GP19 = buttons 1..12, GP20 = button 13 (encoder push), each to GND
    SETUP   : GP22 to GND (hold it + press a button to configure, see SetupMenu.h)
    Pots    : GP26 = Z, GP27 = Zrotate, GP28 = sliderLeft
    OLED    : SDA GP0, SCL GP1, 3V3 and GND
    Free    : GP21

  Cores (config.h): ADC tasks + output task on core 1; OLED, console, setup()/loop() and USB on core 0.
*/

#include <Arduino.h>
#include <Joystick.h>
#include <FreeRTOS.h>
#include <task.h>
#include <math.h>

#include "config.h"
#include "HX717.h"
#include "LoadCellTask.h"
#include "ForceAxis.h"
#include "ButtonInput.h"
#include "EncoderInput.h"
#include "PotInput.h"
#include "SetupMenu.h"
#include "Telemetry.h"
#include "SerialConsole.h"
#include "OledDisplay.h"
#include "CoreTask.h"

// Ask the host to poll HID every 1 ms (default is 10 ms)
int usb_hid_poll_interval = 1;

static LoadCellTaskOptions makeOptions(const char *name) {
  LoadCellTaskOptions o;
  o.name = name;
  o.core = kCoreAdc;            // pin the ADC task (and its DOUT interrupt) to this core
  o.staleMs        = LOAD_CELL_STALE_MS;
  o.stuckSamples   = LOAD_CELL_STUCK_SAMPLES;
  o.tareMaxSpread  = TARE_MAX_SPREAD;
  o.tareMaxRetries = TARE_MAX_RETRIES;
  return o;
}

// ---- Objects ----
HX717        adcX(X_DOUT, X_SCK, 1);          // 1 extra pulse = channel A, gain 128
HX717        adcY(Y_DOUT, Y_SCK, 1);
LoadCellTask cellX(adcX, makeOptions("hx717_x"));
LoadCellTask cellY(adcY, makeOptions("hx717_y"));
ForceAxis    axisX;
ForceAxis    axisY;
Telemetry    telemetry;

ButtonInput  buttons(BUTTON_PINS, sizeof(BUTTON_PINS), 5, BUTTON_ENABLE_MASK);
EncoderInput encoder(ENC_A, ENC_B, ENC_PULSE_MS, ENC_REVERSE);
PotInput     pots[3] = { PotInput(26, POT_Z_INVERT,  POT_Z_LO,  POT_Z_HI),
                         PotInput(27, POT_ZR_INVERT, POT_ZR_LO, POT_ZR_HI),
                         PotInput(28, POT_SL_INVERT, POT_SL_LO, POT_SL_HI) };
SetupMenu    menu(SETUP_INDEX);

// ---- Optional features: with the switch commented out in config.h these do not exist ----
#ifdef ENABLE_SERIAL_DEBUG
SerialConsole console;
#define DEBUG_PUBLISH(i, d, v) console.publish((i), (d), (v))
#else
#define DEBUG_PUBLISH(i, d, v) ((void)0)
#endif

#ifdef ENABLE_OLED
OledDisplay oled(telemetry);
#endif

// Hooks called by the setup menu
static void onResetPeak() { telemetry.resetPeak(); }
static void onNextPage() {
#ifdef ENABLE_OLED
  oled.nextPage();
#endif
}

// One force axis -> 1..1023. A sensor that is not ready or has a fault gives centre, never its last value.
static int forceAxisOut(uint8_t i, LoadCellTask &cell, ForceAxis &axis) {
  const uint8_t fault = cell.fault();
  telemetry.cellFault[i] = fault;
  telemetry.tareWait[i]  = cell.tareWaiting();
  if (!cell.ready() || fault != 0) {
    telemetry.axis[i] = ForceAxis::kCenter;
    return ForceAxis::kCenter;
  }
  const long  o = cell.offset();
  const float f = cell.filtered();
  const float d = f - (float)o;
  const int   v = axis.compute(f, o);
  telemetry.delta[i] = d;
  telemetry.axis[i]  = v;
  if (fabsf(d) > telemetry.peak[i]) telemetry.peak[i] = fabsf(d);
  DEBUG_PUBLISH(i, d, v);
  return v;
}

// ---- Output task: everything goes into one USB report, 1 kHz ----
void hidTask(void *) {
  TickType_t period = pdMS_TO_TICKS(1);
  if (period == 0) period = 1;
  TickType_t last = xTaskGetTickCount();
  uint32_t tick = 0;
  uint8_t lastPulse = 0;

  for (;;) {
    vTaskDelayUntil(&last, period);
    const uint32_t t0 = micros();
    tick++;
    telemetry.coreHid = core_task::currentCore();   // for the OLED SYSTEM page

    // ---- Buttons + setup menu ----
    uint32_t mask = 0;
    bool inSetup = false;
    if (kButtons) {
      buttons.poll();
      const uint32_t raw = buttons.mask();
      telemetry.buttonsRaw = raw;
      mask = menu.update(raw, millis());       // removes the SETUP button and its combos
      inSetup = menu.active();
      telemetry.setupActive = inSetup;
    }

    // ---- Encoder ----
    if (kEncoder) {
      encoder.poll();
      const uint8_t p = encoder.pulses(millis());
      if ((p & 0x01) && !(lastPulse & 0x01)) { telemetry.encCount = telemetry.encCount + 1; telemetry.encDir = 1; }
      if ((p & 0x02) && !(lastPulse & 0x02)) { telemetry.encCount = telemetry.encCount - 1; telemetry.encDir = -1; }
      lastPulse = p;
      if (!inSetup) {                          // no encoder pulses to the game while in setup
        if (p & 0x01) mask |= (1u << ENC_CW_BIT);
        if (p & 0x02) mask |= (1u << ENC_CCW_BIT);
      }
    }

    // ---- Pots: one pot per millisecond in rotation, so each is read every 5 ms ----
    const uint8_t slot = tick % 5;
    if (slot < 3 && kPotOn[slot]) pots[slot].poll();
    int pv[3];
    for (uint8_t i = 0; i < 3; i++) {
      pv[i] = kPotOn[i] ? pots[i].value() : 512;   // disabled pot = centred
      telemetry.pot[i] = pv[i];
    }
    telemetry.potLearning = menu.potLearning();
    for (uint8_t i = 0; i < 3; i++) {              // raw min / max seen so far (shown on the OLED while learning)
      telemetry.potRawMin[i] = pots[i].learnMin();
      telemetry.potRawMax[i] = pots[i].learnMax();
    }

    // ---- Force axes (each one is centre until its first tare is done, and while its sensor has a fault) ----
    const int vx = forceAxisOut(0, cellX, axisX);
    const int vy = forceAxisOut(1, cellY, axisY);

    // ---- Send ----
    Joystick.X(vx);
    Joystick.Y(vy);
    Joystick.Z(pv[0]);
    Joystick.Zrotate(pv[1]);
    Joystick.sliderLeft(pv[2]);
    // Numbering is 1-based: mask bit i -> joystick button i+1
    for (uint8_t i = 0; i < 32; i++) {
      Joystick.button(i + 1, (mask >> i) & 1u);
    }
    Joystick.send_now();

    telemetry.hidReports = telemetry.hidReports + 1;
    telemetry.hidBusyUs  = telemetry.hidBusyUs + (micros() - t0);
  }
}

void setup() {
#ifdef ENABLE_SERIAL_DEBUG
  Serial.begin(115200);
#endif

  Joystick.useManualSend(true);   // hidTask calls send_now() once per report
  Joystick.begin();

  adcX.begin();
  adcY.begin();
  axisX.begin();
  axisY.begin();

  // Defaults from config.h (the setup menu "reset" action returns to these)
  ForceAxisConfig dx = { DEFAULT_MAX_COUNTS, DEFAULT_DEADZONE, DEFAULT_EXPO, DEFAULT_INVERT_X };
  ForceAxisConfig dy = { DEFAULT_MAX_COUNTS, DEFAULT_DEADZONE, DEFAULT_EXPO, DEFAULT_INVERT_Y };
  axisX.setConfig(dx);
  axisY.setConfig(dy);

  if (kButtons) buttons.begin();
  if (kEncoder) encoder.begin();
  for (uint8_t i = 0; i < 3; i++) if (kPotOn[i]) pots[i].begin();

  telemetry.buttonsEnabled   = kButtons;
  telemetry.buttonEnableMask = BUTTON_ENABLE_MASK;
  telemetry.encoderEnabled   = kEncoder;
  for (uint8_t i = 0; i < 3; i++) telemetry.potEnabled[i] = kPotOn[i];

  menu.addAxis(axisX, cellX);
  menu.addAxis(axisY, cellY);
  menu.addPots(pots, kPotOn, 3);
  menu.setHooks(onResetPeak, onNextPage);
  menu.enableFlash(kSave);

  // Safe mode: hold the SETUP button while plugging in -> saved settings are NOT loaded (defaults are used).
  // Use it if a bad saved setting makes the stick unusable; then fix it and save with SETUP + 9.
  bool safeMode = false;
  if (kButtons && ((BUTTON_ENABLE_MASK >> SETUP_INDEX) & 1u)) {
    delay(20);                                    // let the pull-up settle
    safeMode = (digitalRead(BUTTON_PINS[SETUP_INDEX]) == LOW);
  }
  menu.begin(!safeMode);          // loads saved settings from flash, if enabled and present

#ifdef ENABLE_SERIAL_DEBUG
  console.addAxis("X", axisX, cellX);
  console.addAxis("Y", axisY, cellY);
  console.addPots(pots, kPotOn, 3);
  console.begin(1, 2048, kCoreConsole);
  if (safeMode) Serial.println("SAFE MODE: saved settings not loaded, defaults in use.");
#endif

  cellX.begin();                  // each starts its own acquisition task + auto-tare
  cellY.begin();

#ifdef ENABLE_OLED
  oled.addAxis(axisX, cellX);
  oled.addAxis(axisY, cellY);
  oled.setMessageSource(&menu);
  oled.setCountsPerKg(COUNTS_PER_KG);
  oled.begin(OLED_SDA, OLED_SCL, OLED_I2C_HZ, OLED_REFRESH_MS, 1, 1536, kCoreOled);
#endif

  core_task::create(hidTask, "hid", 1024, NULL, 2, NULL, kCoreHid);
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000)); // all the work happens in the tasks
}
