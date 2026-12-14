#pragma once
#include <Arduino.h>

/*
  Mechanical quadrature rotary encoder (A and B to GND, internal pull-ups used),
  decoded with a state table. Designed for encoders with 4 steps per detent
  (most EC11 types): one detent = one event.

  The events are turned into short button pulses, because games see an encoder
  as two buttons (clockwise / counter-clockwise).

  Call poll() about once per millisecond, and pulses(millis()) once per report.
    pulses() bit 0 = CW pulse active, bit 1 = CCW pulse active
*/
class EncoderInput {
public:
  EncoderInput(uint8_t pinA, uint8_t pinB, uint16_t pulseMs = 20, bool reverse = false);

  void begin();
  void poll();
  uint8_t pulses(uint32_t nowMs);

private:
  enum Phase : uint8_t { IDLE, ON, GAP };

  uint8_t  _a, _b;
  uint16_t _pulseMs;
  bool     _reverse;
  uint8_t  _state;
  uint8_t  _pendingCW, _pendingCCW;
  Phase    _phase;
  bool     _dirCW;
  uint32_t _phaseStart;
};
