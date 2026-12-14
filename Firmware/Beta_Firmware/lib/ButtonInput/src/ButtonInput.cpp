#include "ButtonInput.h"

ButtonInput::ButtonInput(const uint8_t *pins, uint8_t count, uint8_t debounceMs, uint32_t enabledMask)
  : _pins(pins), _count(count > 32 ? 32 : count), _debounce(debounceMs ? debounceMs : 1),
    _enabled(enabledMask), _mask(0) {
  for (uint8_t i = 0; i < 32; i++) _counter[i] = 0;
}

void ButtonInput::begin() {
  for (uint8_t i = 0; i < _count; i++) {
    if (_enabled & (1u << i)) pinMode(_pins[i], INPUT_PULLUP);
  }
}

// Integrating debounce: the state only flips after the pin has been stable for
// _debounce consecutive polls.
void ButtonInput::poll() {
  for (uint8_t i = 0; i < _count; i++) {
    if (!(_enabled & (1u << i))) continue;              // disabled button: skipped entirely
    bool pressed = (digitalRead(_pins[i]) == LOW);
    if (pressed) {
      if (_counter[i] < _debounce) _counter[i]++;
      if (_counter[i] == _debounce) _mask |= (1u << i);
    } else {
      if (_counter[i] > 0) _counter[i]--;
      if (_counter[i] == 0) _mask &= ~(1u << i);
    }
  }
}
