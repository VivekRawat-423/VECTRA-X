#pragma once
#include <Arduino.h>

/*
  Potentiometer on a Pico ADC pin (GP26, GP27, GP28), wiper to the pin, ends to 3V3(OUT) and AGND.
  Oversamples, smooths, and gives a 0..1023 value with hysteresis so a still pot does not flicker.

  End points: lo / hi are the 12-bit raw readings (0..4095) at the two ends of travel.
  They can be set three ways:
    - defaults in config.h (POT_Z_LO / POT_Z_HI, ...)
    - learned at run time: startLearn(), move the pot over its full travel, finishLearn()
    - loaded from flash (see SettingsStore)
  After learning, a small margin is kept so the output really reaches 0 and 1023.
*/
struct PotEnds {
  uint16_t lo;
  uint16_t hi;
};

class PotInput {
public:
  static constexpr uint16_t kAdcMax  = 4095;
  static constexpr uint16_t kMinSpan = 400;    // a pot must travel at least this many raw counts

  PotInput(uint8_t pin, bool invert = false, uint16_t lo = 40, uint16_t hi = 4055,
           float smoothing = 0.2f, uint8_t oversample = 8);

  void begin();                // also sets the ADC to 12-bit
  void poll();                 // one burst of ADC reads
  int  value() const { return _out; }   // 0..1023

  // ---- end points ----
  uint16_t lo() const { return _lo; }
  uint16_t hi() const { return _hi; }
  bool setEnds(uint16_t lo, uint16_t hi);   // false (and unchanged) if out of range / span too small
  void resetEnds() { _lo = _defLo; _hi = _defHi; }   // back to the config.h values

  // ---- learning the end points ----
  void startLearn();           // begin tracking the lowest / highest reading
  bool finishLearn();          // apply what was seen; false = pot barely moved, old ends kept
  void cancelLearn() { _learn = false; }
  bool learning() const { return _learn; }
  int  learnMin() const { return (int)_minRaw; }   // raw 12-bit values seen so far while learning
  int  learnMax() const { return (int)_maxRaw; }

private:
  uint8_t  _pin;
  bool     _invert;
  volatile uint16_t _lo, _hi;
  uint16_t _defLo, _defHi;
  float    _smoothing;
  uint8_t  _oversample;
  float    _filt;
  bool     _have;
  int      _out;
  volatile bool  _learn;
  volatile float _minRaw, _maxRaw;
};
