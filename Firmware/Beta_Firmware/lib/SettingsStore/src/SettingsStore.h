#pragma once
#include <Arduino.h>
#include "ForceAxis.h"
#include "PotInput.h"

/*
  Saves / loads the force-axis settings and the pot end points in the Pico's flash
  (EEPROM emulation). Each stored block has a magic number, version and checksum, so a
  blank or corrupted flash is detected and the defaults are used instead.
  The two blocks are independent: settings saved by an older firmware (axes only) still load.
*/
class SettingsStore {
public:
  static constexpr uint8_t kMaxAxes = 4;
  static constexpr uint8_t kMaxPots = 3;

  // Returns true if valid settings were found; fills out[0..count-1].
  static bool load(ForceAxisConfig *out, uint8_t count);

  // Returns true if valid pot end points were found; fills out[0..count-1].
  static bool loadPots(PotEnds *out, uint8_t count);

  // Writes settings to flash (pots optional). Takes tens of milliseconds and pauses the code while it runs.
  static bool save(const ForceAxisConfig *in, uint8_t count, const PotEnds *pots = nullptr, uint8_t potCount = 0);
};
