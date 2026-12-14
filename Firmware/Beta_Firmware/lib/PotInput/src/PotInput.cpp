#include "PotInput.h"
#include <math.h>

PotInput::PotInput(uint8_t pin, bool invert, uint16_t lo, uint16_t hi, float smoothing, uint8_t oversample)
  : _pin(pin), _invert(invert), _lo(lo), _hi(hi), _defLo(lo), _defHi(hi), _smoothing(smoothing),
    _oversample(oversample ? oversample : 1), _filt(0), _have(false), _out(0),
    _learn(false), _minRaw((float)kAdcMax), _maxRaw(0.0f) {}

void PotInput::begin() {
  analogReadResolution(12);
}

bool PotInput::setEnds(uint16_t lo, uint16_t hi) {
  if (hi > kAdcMax || hi <= lo || (uint16_t)(hi - lo) < kMinSpan) return false;
  _lo = lo;
  _hi = hi;
  return true;
}

void PotInput::startLearn() {
  _minRaw = (float)kAdcMax;
  _maxRaw = 0.0f;
  _learn  = true;
}

bool PotInput::finishLearn() {
  _learn = false;
  const float span = _maxRaw - _minRaw;
  if (_maxRaw <= _minRaw || span < (float)kMinSpan) return false;
  const float margin = span * 0.01f + 2.0f;      // so the output can reach both 0 and 1023
  float lo = _minRaw + margin;
  float hi = _maxRaw - margin;
  if (lo < 0.0f) lo = 0.0f;
  if (hi > (float)kAdcMax) hi = (float)kAdcMax;
  return setEnds((uint16_t)(lo + 0.5f), (uint16_t)(hi + 0.5f));
}

void PotInput::poll() {
  uint32_t sum = 0;
  for (uint8_t i = 0; i < _oversample; i++) sum += analogRead(_pin);
  float avg = (float)sum / (float)_oversample;

  if (!_have) { _filt = avg; _have = true; }
  else        { _filt += _smoothing * (avg - _filt); }

  if (_learn) {
    if (_filt < _minRaw) _minRaw = _filt;
    if (_filt > _maxRaw) _maxRaw = _filt;
  }

  const float lo = (float)_lo;
  float span = (float)_hi - lo;
  if (span < 1.0f) span = 1.0f;
  float n = (_filt - lo) / span;
  if (n < 0.0f) n = 0.0f;
  if (n > 1.0f) n = 1.0f;
  if (_invert) n = 1.0f - n;

  float v = n * 1023.0f;
  // Hysteresis: only move the output when the value left the current step by a margin
  if (fabsf(v - (float)_out) >= 0.75f) _out = (int)(v + 0.5f);
}
