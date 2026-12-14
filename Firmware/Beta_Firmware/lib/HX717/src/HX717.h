#pragma once
#include <Arduino.h>

/*
  Low-level HX717 driver (bit-banged serial interface).
  Knows nothing about tasks, filtering or joysticks.

  pulsesAfter24 selects the NEXT conversion (datasheet Table 3):
    1 = channel A, gain 128   (total 25 pulses)
    2 = channel B, gain 64
    3 = channel A, gain 64
    4 = channel B, gain 8
*/
class HX717 {
public:
  HX717(uint8_t doutPin, uint8_t sckPin, uint8_t pulsesAfter24 = 1);

  void begin();                       // configure pins, hold PD_SCK low
  void reset();                       // power-down/up pulse, restarts the ADC

  bool ready() const { return digitalRead(_dout) == LOW; }   // DOUT low = sample ready

  // Clock out one 24-bit sample, sign-extended. Call only when ready() is true.
  long readNow();

  uint8_t doutPin() const { return _dout; }

private:
  uint8_t _dout;
  uint8_t _sck;
  uint8_t _pulses;
};
