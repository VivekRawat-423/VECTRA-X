#pragma once
#include <Arduino.h>
#include "ForceAxis.h"
#include "LoadCellTask.h"
#include "PotInput.h"

/*
  Set up the stick with the HOTAS buttons only, no serial monitor needed.

  HOLD the setup button, then press one of the buttons below. While the setup button
  is held, no button presses (or encoder turns) are sent to the game.
  The on-board LED is on while the setup button is held and blinks to confirm actions,
  and the OLED (if fitted) shows a text message.

    index  button   action
      0    1        tare all axes (sticks untouched)
      1    2        calibrate: push an axis as hard as you want = 100%, hold, press this
                    (the axis with the larger push is calibrated)
      2    3        invert axis 0 (X)
      3    4        invert axis 1 (Y)
      4    5        expo up        (both axes)
      5    6        expo down      (both axes)
      6    7        deadzone up    (both axes)
      7    8        deadzone down  (both axes)
      8    9        SAVE to flash
      9    10       reset to the defaults from config.h (not saved until you SAVE)
     10    11       reset the peak-force readout on the OLED
     11    12       next OLED page
     12    13       pot end points: press once, move each pot over its FULL travel (both ends),
                    press again to apply. Then SAVE (9). A pot that barely moved keeps its old ends.
                    While learning the OLED shows "CAL" and the raw min-max per pot.

  LED feedback: 1 short blink = done, 2 = calibrated / reset, 3 = saved, 1 long blink = failed.
  Reset to defaults (10) also puts the pot end points back to the config.h values.
*/
class SetupMenu {
public:
  static constexpr uint8_t kMaxAxes = 4;
  typedef void (*Hook)();

  // setupIndex = position of the setup button in the button mask (bit number)
  explicit SetupMenu(uint8_t setupIndex, int ledPin = LED_BUILTIN);

  // Register an axis. Its CURRENT settings are remembered as the defaults for action 9,
  // so set the config.h defaults on the axis before calling this.
  bool addAxis(ForceAxis &axis, LoadCellTask &cell);

  // Register the pots (for end-point learning and save / load). Call before begin().
  void addPots(PotInput *pots, const bool *enabled, uint8_t count);
  bool potLearning() const;                       // true while the end points are being learned

  void setHooks(Hook resetPeak, Hook nextPage);   // optional callbacks (OLED page / peak)
  void enableFlash(bool on);                      // allow save / load from flash
  // LED pin + load saved settings (if enabled). loadSaved = false is "safe mode": defaults stay in
  // use, nothing is read from flash (saving with SETUP + 9 then overwrites the old saved data).
  void begin(bool loadSaved = true);

  // Call every cycle with the debounced button mask. Returns the mask to send to the game.
  uint32_t update(uint32_t buttons, uint32_t nowMs);

  bool active() const { return _active; }         // true while the setup button is held

  // Short text describing the last action (for ~2 s), or nullptr
  const char *message(uint32_t nowMs) const;

private:
  void doAction(uint8_t index);
  void calibrate();
  void togglePotLearn();
  void save();
  void say(const char *fmt, ...);
  void blink(uint8_t count, uint16_t ms = 120);
  void updateLed(uint32_t now, bool held);

  uint8_t  _setupIndex;
  int      _led;
  ForceAxis       *_axes[kMaxAxes];
  LoadCellTask    *_cells[kMaxAxes];
  ForceAxisConfig  _defaults[kMaxAxes];
  uint8_t  _count;
  PotInput   *_pots;
  const bool *_potOn;
  uint8_t  _potCount;
  bool     _flash;
  Hook     _resetPeak, _nextPage;

  uint32_t _now;
  uint32_t _prev;
  uint32_t _suppress;
  bool     _active;

  char     _msg[24];
  uint32_t _msgUntil;

  uint8_t  _blinkSteps, _blinkIdx;
  uint16_t _blinkMs;
  uint32_t _blinkT;
  int      _ledLevel;
};
