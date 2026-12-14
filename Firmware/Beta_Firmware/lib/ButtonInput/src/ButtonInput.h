#pragma once
#include <Arduino.h>

/*
  Debounced push buttons wired between a GPIO and GND (internal pull-up used).
  Up to 32 buttons. Call poll() about once per millisecond.
  mask() bit i = 1 while button i (index in the pins array) is pressed.

  enabledMask: bit i = 0 turns button i off completely (pin not even read).
*/
class ButtonInput {
public:
  // pins must stay valid for the life of the object (use a static/global array)
  ButtonInput(const uint8_t *pins, uint8_t count, uint8_t debounceMs = 5,
              uint32_t enabledMask = 0xFFFFFFFFu);

  void begin();
  void poll();
  uint32_t mask() const { return _mask; }

private:
  const uint8_t *_pins;
  uint8_t  _count;
  uint8_t  _debounce;
  uint32_t _enabled;
  uint8_t  _counter[32];
  uint32_t _mask;
};
