#include "ForceAxis.h"
#include <math.h>
#include <cmath>

ForceAxis::ForceAxis() : _cfg{500000.0f, 0.03f, 0.30f, false}, _mutex(NULL) {}
ForceAxis::ForceAxis(const ForceAxisConfig &initial) : _cfg(sanitize(initial)), _mutex(NULL) {}

void ForceAxis::begin() {
  if (_mutex == NULL) _mutex = xSemaphoreCreateMutex();
}

void ForceAxis::lock() const   { if (_mutex) xSemaphoreTake(_mutex, portMAX_DELAY); }
void ForceAxis::unlock() const { if (_mutex) xSemaphoreGive(_mutex); }

ForceAxisConfig ForceAxis::config() const {
  lock();
  ForceAxisConfig c = _cfg;
  unlock();
  return c;
}

ForceAxisConfig ForceAxis::sanitize(const ForceAxisConfig &in) {
  const ForceAxisConfig d = defaults();
  ForceAxisConfig c = in;
  if (!std::isfinite(c.maxCounts)) c.maxCounts = d.maxCounts;
  c.maxCounts = fminf(fmaxf(c.maxCounts, kMinMaxCounts), kMaxMaxCounts);
  if (!std::isfinite(c.deadzone))  c.deadzone = d.deadzone;
  c.deadzone = fminf(fmaxf(c.deadzone, 0.0f), 0.3f);
  if (!std::isfinite(c.expo))      c.expo = d.expo;
  c.expo = fminf(fmaxf(c.expo, 0.0f), 1.0f);
  return c;
}

void ForceAxis::setConfig(const ForceAxisConfig &in) {
  const ForceAxisConfig c = sanitize(in);
  lock();
  _cfg = c;
  unlock();
}

ForceAxisConfig ForceAxis::defaults() {
  ForceAxisConfig c = {500000.0f, 0.03f, 0.30f, false};
  return c;
}

void ForceAxis::setMaxCounts(float counts) {
  if (!std::isfinite(counts)) return;
  counts = fminf(fmaxf(counts, kMinMaxCounts), kMaxMaxCounts);
  lock();
  _cfg.maxCounts = counts;
  unlock();
}

float ForceAxis::adjustExpo(float delta) {
  lock();
  _cfg.expo = fminf(fmaxf(_cfg.expo + delta, 0.0f), 1.0f);
  float v = _cfg.expo;
  unlock();
  return v;
}

float ForceAxis::adjustDeadzone(float delta) {
  lock();
  _cfg.deadzone = fminf(fmaxf(_cfg.deadzone + delta, 0.0f), 0.3f);
  float v = _cfg.deadzone;
  unlock();
  return v;
}

bool ForceAxis::toggleInvert() {
  lock();
  _cfg.invert = !_cfg.invert;
  bool v = _cfg.invert;
  unlock();
  return v;
}

int ForceAxis::compute(float filtered, long offset) const {
  return compute(filtered, offset, config());
}

int ForceAxis::compute(float filtered, long offset, const ForceAxisConfig &c) {
  if (!(c.maxCounts >= 1.0f) || !std::isfinite(filtered)) return kCenter;   // never divide by zero / NaN
  float n = (filtered - (float)offset) / c.maxCounts;    // about -1..+1
  if (c.invert) n = -n;
  if (n >  1.0f) n =  1.0f;
  if (n < -1.0f) n = -1.0f;

  if (c.deadzone > 0.99f) return kCenter;
  float a = fabsf(n);                                    // deadzone, rescaled to still reach +/-1
  if (a < c.deadzone) {
    n = 0;
  } else {
    a = (a - c.deadzone) / (1.0f - c.deadzone);
    n = (n < 0) ? -a : a;
  }

  n = (1.0f - c.expo) * n + c.expo * n * n * n;          // expo: blend of linear and cubic
  return (int)((float)kCenter + n * 511.0f);
}
