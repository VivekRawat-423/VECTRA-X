#include "EncoderInput.h"

// Full-step state table (one event per detent for 4-steps-per-detent encoders)
#define R_START     0x0
#define R_CW_FINAL  0x1
#define R_CW_BEGIN  0x2
#define R_CW_NEXT   0x3
#define R_CCW_BEGIN 0x4
#define R_CCW_FINAL 0x5
#define R_CCW_NEXT  0x6
#define DIR_NONE    0x00
#define DIR_CW      0x10
#define DIR_CCW     0x20

static const uint8_t kTable[7][4] = {
  /* R_START     */ { R_START,    R_CW_BEGIN,  R_CCW_BEGIN, R_START },
  /* R_CW_FINAL  */ { R_CW_NEXT,  R_START,     R_CW_FINAL,  R_START | DIR_CW },
  /* R_CW_BEGIN  */ { R_CW_NEXT,  R_CW_BEGIN,  R_START,     R_START },
  /* R_CW_NEXT   */ { R_CW_NEXT,  R_CW_BEGIN,  R_CW_FINAL,  R_START },
  /* R_CCW_BEGIN */ { R_CCW_NEXT, R_START,     R_CCW_BEGIN, R_START },
  /* R_CCW_FINAL */ { R_CCW_NEXT, R_CCW_FINAL, R_START,     R_START | DIR_CCW },
  /* R_CCW_NEXT  */ { R_CCW_NEXT, R_CCW_FINAL, R_CCW_BEGIN, R_START },
};

static const uint8_t kMaxPending = 50;   // limit backlog if the knob is spun very fast

EncoderInput::EncoderInput(uint8_t pinA, uint8_t pinB, uint16_t pulseMs, bool reverse)
  : _a(pinA), _b(pinB), _pulseMs(pulseMs), _reverse(reverse),
    _state(R_START), _pendingCW(0), _pendingCCW(0),
    _phase(IDLE), _dirCW(true), _phaseStart(0) {}

void EncoderInput::begin() {
  pinMode(_a, INPUT_PULLUP);
  pinMode(_b, INPUT_PULLUP);
}

void EncoderInput::poll() {
  uint8_t pins = (digitalRead(_b) << 1) | digitalRead(_a);
  _state = kTable[_state & 0x0F][pins];
  uint8_t dir = _state & 0x30;

  if (dir == DIR_CW || dir == DIR_CCW) {
    bool cw = (dir == DIR_CW);
    if (_reverse) cw = !cw;
    if (cw)  { if (_pendingCW  < kMaxPending) _pendingCW++;  }
    else     { if (_pendingCCW < kMaxPending) _pendingCCW++; }
  }
}

// Turns pending detents into pulses: ON for pulseMs, then OFF for pulseMs, so even
// fast turning gives the game clean separate presses.
uint8_t EncoderInput::pulses(uint32_t now) {
  if (_phase == ON && now - _phaseStart >= _pulseMs) {
    _phase = GAP;
    _phaseStart = now;
  }
  if (_phase == GAP && now - _phaseStart >= _pulseMs) {
    _phase = IDLE;
  }
  if (_phase == IDLE && (_pendingCW > 0 || _pendingCCW > 0)) {
    if (_pendingCW >= _pendingCCW) { _dirCW = true;  _pendingCW--;  }
    else                           { _dirCW = false; _pendingCCW--; }
    _phase = ON;
    _phaseStart = now;
  }
  if (_phase == ON) return _dirCW ? 0x01 : 0x02;
  return 0;
}
