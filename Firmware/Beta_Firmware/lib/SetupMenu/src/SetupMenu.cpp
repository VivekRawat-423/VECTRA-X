#include "SetupMenu.h"
#include "SettingsStore.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>

namespace {
const float   kMinDeflection = 20000.0f;   // raw counts; below this a calibration is refused
const float   kExpoStep      = 0.05f;
const float   kDeadzoneStep  = 0.01f;
const uint8_t kNumActions    = 13;         // action buttons are indexes 0..12
inline int pct(float v) { return (int)(v * 100.0f + 0.5f); }
}

SetupMenu::SetupMenu(uint8_t setupIndex, int ledPin)
  : _setupIndex(setupIndex), _led(ledPin), _count(0), _pots(nullptr), _potOn(nullptr), _potCount(0), _flash(false),
    _resetPeak(nullptr), _nextPage(nullptr),
    _now(0), _prev(0), _suppress(0), _active(false), _msgUntil(0),
    _blinkSteps(0), _blinkIdx(0), _blinkMs(120), _blinkT(0), _ledLevel(-1) {
  for (uint8_t i = 0; i < kMaxAxes; i++) { _axes[i] = nullptr; _cells[i] = nullptr; }
  _msg[0] = 0;
}

bool SetupMenu::addAxis(ForceAxis &axis, LoadCellTask &cell) {
  if (_count >= kMaxAxes) return false;
  _axes[_count]     = &axis;
  _cells[_count]    = &cell;
  _defaults[_count] = axis.config();
  _count++;
  return true;
}

void SetupMenu::addPots(PotInput *pots, const bool *enabled, uint8_t count) {
  _pots = pots;
  _potOn = enabled;
  _potCount = count;
}

bool SetupMenu::potLearning() const {
  for (uint8_t i = 0; i < _potCount; i++) if (_potOn[i] && _pots[i].learning()) return true;
  return false;
}

void SetupMenu::setHooks(Hook resetPeak, Hook nextPage) { _resetPeak = resetPeak; _nextPage = nextPage; }
void SetupMenu::enableFlash(bool on) { _flash = on; }

void SetupMenu::begin(bool loadSaved) {
  pinMode(_led, OUTPUT);
  digitalWrite(_led, LOW);
  _ledLevel = LOW;

  if (!loadSaved) {                                // safe mode: show it for a few seconds, blink the LED
    say("SAFE MODE: defaults");
    _msgUntil = _now + 5000;
    blink(3, 200);
    return;
  }
  if (!_flash) return;
  // Load saved settings (if any) into the axes
  ForceAxisConfig cfg[kMaxAxes];
  for (uint8_t i = 0; i < _count; i++) cfg[i] = _axes[i]->config();
  if (SettingsStore::load(cfg, _count)) {
    for (uint8_t i = 0; i < _count; i++) _axes[i]->setConfig(cfg[i]);
  }
  // Saved pot end points (setEnds ignores values that are out of range)
  PotEnds ends[SettingsStore::kMaxPots];
  for (uint8_t i = 0; i < _potCount && i < SettingsStore::kMaxPots; i++) ends[i] = { _pots[i].lo(), _pots[i].hi() };
  if (_potCount > 0 && SettingsStore::loadPots(ends, _potCount)) {
    for (uint8_t i = 0; i < _potCount && i < SettingsStore::kMaxPots; i++) _pots[i].setEnds(ends[i].lo, ends[i].hi);
  }
}

const char *SetupMenu::message(uint32_t nowMs) const {
  return ((int32_t)(_msgUntil - nowMs) > 0 && _msg[0]) ? _msg : nullptr;
}

uint32_t SetupMenu::update(uint32_t buttons, uint32_t now) {
  _now = now;
  const uint32_t setupBit = 1u << _setupIndex;
  const bool     held     = (buttons & setupBit) != 0;
  const uint32_t others   = buttons & ~setupBit;
  const uint32_t edges    = others & ~_prev;     // newly pressed since the last call
  _prev = others;

  _active = held;
  if (held) {
    for (uint8_t i = 0; i < kNumActions; i++) {
      if (edges & (1u << i)) doAction(i);
    }
    _suppress |= others;      // nothing goes to the game while setup is held...
  }
  _suppress &= others;        // ...and buttons stay hidden until they are released

  updateLed(now, held);
  return others & ~_suppress;
}

void SetupMenu::doAction(uint8_t index) {
  switch (index) {
    case 0:
      for (uint8_t i = 0; i < _count; i++) _cells[i]->requestTare();
      say("TARE - hands off");
      blink(1);
      break;
    case 1: calibrate(); break;
    case 2:
      if (_count > 0) { bool v = _axes[0]->toggleInvert(); say("X INVERT %s", v ? "ON" : "OFF"); blink(1); }
      break;
    case 3:
      if (_count > 1) { bool v = _axes[1]->toggleInvert(); say("Y INVERT %s", v ? "ON" : "OFF"); blink(1); }
      break;
    case 4: { float v = 0; for (uint8_t i = 0; i < _count; i++) v = _axes[i]->adjustExpo(+kExpoStep);
              say("EXPO %d%%", pct(v)); blink(1); break; }
    case 5: { float v = 0; for (uint8_t i = 0; i < _count; i++) v = _axes[i]->adjustExpo(-kExpoStep);
              say("EXPO %d%%", pct(v)); blink(1); break; }
    case 6: { float v = 0; for (uint8_t i = 0; i < _count; i++) v = _axes[i]->adjustDeadzone(+kDeadzoneStep);
              say("DEADZONE %d%%", pct(v)); blink(1); break; }
    case 7: { float v = 0; for (uint8_t i = 0; i < _count; i++) v = _axes[i]->adjustDeadzone(-kDeadzoneStep);
              say("DEADZONE %d%%", pct(v)); blink(1); break; }
    case 8: save(); break;
    case 9:
      for (uint8_t i = 0; i < _count; i++) _axes[i]->setConfig(_defaults[i]);
      for (uint8_t i = 0; i < _potCount; i++) { _pots[i].cancelLearn(); _pots[i].resetEnds(); }
      say("DEFAULTS (not saved)");
      blink(2);
      break;
    case 10:
      if (_resetPeak) _resetPeak();
      say("PEAK RESET");
      blink(1);
      break;
    case 11:
      if (_nextPage) _nextPage();
      break;
    case 12: togglePotLearn(); break;
    default: break;
  }
}

// Calibrate the axis that is being pushed the hardest
void SetupMenu::calibrate() {
  float best = 0;
  int bestIdx = -1;
  bool faulty = false;
  for (uint8_t i = 0; i < _count; i++) {
    if (!_cells[i]->ready() || _cells[i]->fault() != 0) { faulty = true; continue; }   // never calibrate on a bad signal
    float d = fabsf(_cells[i]->filtered() - (float)_cells[i]->offset());
    if (d > best) { best = d; bestIdx = i; }
  }
  if (bestIdx < 0 || best < kMinDeflection) {
    say(faulty && bestIdx < 0 ? "CAL FAIL: sensor fault" : "CAL FAIL: push more");
    blink(1, 600);
    return;
  }
  _axes[bestIdx]->setMaxCounts(best);
  say("CAL %c = %dk", 'X' + bestIdx, (int)(best / 1000.0f));
  blink(2);
}

// First press: start tracking each pot's lowest / highest reading. Second press: apply.
void SetupMenu::togglePotLearn() {
  bool any = false;
  for (uint8_t i = 0; i < _potCount; i++) any = any || _potOn[i];
  if (!any) { say("NO POTS ENABLED"); blink(1, 600); return; }

  if (!potLearning()) {
    for (uint8_t i = 0; i < _potCount; i++) if (_potOn[i]) _pots[i].startLearn();
    say("POT CAL: sweep pots");
    blink(1);
    return;
  }

  // Message: one mark per pot (Z R S): + = new ends set, - = barely moved (old ends kept), o = pot off
  char marks[4] = { 'o', 'o', 'o', 0 };
  bool allOk = true;
  for (uint8_t i = 0; i < _potCount; i++) {
    if (!_potOn[i]) continue;
    const bool ok = _pots[i].finishLearn();
    if (i < 3) marks[i] = ok ? '+' : '-';
    allOk = allOk && ok;
  }
  say("ENDS Z%c R%c S%c", marks[0], marks[1], marks[2]);
  if (allOk) blink(2); else blink(1, 600);
}

void SetupMenu::save() {
  if (!_flash) { say("SAVE DISABLED"); blink(1, 600); return; }
  ForceAxisConfig cfg[kMaxAxes];
  for (uint8_t i = 0; i < _count; i++) cfg[i] = _axes[i]->config();
  PotEnds ends[SettingsStore::kMaxPots];
  const uint8_t np = (_potCount < SettingsStore::kMaxPots) ? _potCount : SettingsStore::kMaxPots;
  for (uint8_t i = 0; i < np; i++) ends[i] = { _pots[i].lo(), _pots[i].hi() };
  if (SettingsStore::save(cfg, _count, ends, np)) { say("SAVED"); blink(3); }
  else                                  { say("SAVE FAILED"); blink(1, 600); }
}

void SetupMenu::say(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(_msg, sizeof(_msg), fmt, ap);
  va_end(ap);
  _msg[sizeof(_msg) - 1] = 0;
  _msgUntil = _now + 2000;
}

// Non-blocking blink pattern. step even = LED on, step odd = LED off.
void SetupMenu::blink(uint8_t count, uint16_t ms) {
  _blinkSteps = count * 2;
  _blinkIdx   = 0;
  _blinkMs    = ms;
  _blinkT     = _now;
}

void SetupMenu::updateLed(uint32_t now, bool held) {
  int level;
  if (_blinkSteps > 0) {
    if (now - _blinkT >= _blinkMs) {
      _blinkT = now;
      _blinkIdx++;
      if (_blinkIdx >= _blinkSteps) _blinkSteps = 0;
    }
  }
  if (_blinkSteps > 0) level = (_blinkIdx % 2 == 0) ? HIGH : LOW;
  else                 level = held ? HIGH : LOW;

  if (level != _ledLevel) {          // only touch the pin when it changes
    digitalWrite(_led, level);
    _ledLevel = level;
  }
}
