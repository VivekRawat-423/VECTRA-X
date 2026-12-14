#include "HX717.h"

// PD_SCK high for more than ~60 us powers the chip down, so the clocking must not be
// interrupted. Use a FreeRTOS critical section when FreeRTOS is enabled.
#if defined(PIO_FRAMEWORK_ARDUINO_ENABLE_FREERTOS) || defined(HX717_USE_FREERTOS)
  #include <FreeRTOS.h>
  #include <task.h>
  #define HX717_ENTER_CRITICAL() taskENTER_CRITICAL()
  #define HX717_EXIT_CRITICAL()  taskEXIT_CRITICAL()
#else
  #define HX717_ENTER_CRITICAL() noInterrupts()
  #define HX717_EXIT_CRITICAL()  interrupts()
#endif

HX717::HX717(uint8_t doutPin, uint8_t sckPin, uint8_t pulsesAfter24)
  : _dout(doutPin), _sck(sckPin), _pulses(pulsesAfter24) {}

void HX717::begin() {
  pinMode(_sck, OUTPUT);
  pinMode(_dout, INPUT);
  digitalWrite(_sck, LOW);
}

void HX717::reset() {
  digitalWrite(_sck, HIGH);
  delayMicroseconds(150);             // > 100 us -> power-down; low again wakes the chip
  digitalWrite(_sck, LOW);
}

long HX717::readNow() {
  uint32_t data = 0;

  HX717_ENTER_CRITICAL();
  for (uint8_t i = 0; i < 24; i++) {
    digitalWrite(_sck, HIGH);
    delayMicroseconds(1);
    digitalWrite(_sck, LOW);
    delayMicroseconds(1);
    data = (data << 1) | (digitalRead(_dout) ? 1 : 0);
  }
  for (uint8_t i = 0; i < _pulses; i++) {   // selects channel/gain of the next conversion
    digitalWrite(_sck, HIGH);
    delayMicroseconds(1);
    digitalWrite(_sck, LOW);
    delayMicroseconds(1);
  }
  HX717_EXIT_CRITICAL();

  if (data & 0x800000) data |= 0xFF000000;  // sign-extend 24 -> 32 bit
  return (long)data;
}
