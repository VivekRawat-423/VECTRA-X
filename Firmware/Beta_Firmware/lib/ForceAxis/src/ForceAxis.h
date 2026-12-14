#pragma once
#include <Arduino.h>
#include <FreeRTOS.h>
#include <semphr.h>

/*
  Turns a force reading (raw counts) into a joystick axis value.
  Holds the tunable settings behind a mutex, so one task can change them
  while another task is computing axis values.
*/
struct ForceAxisConfig {
  float maxCounts;   // raw counts above tare that equal 100% deflection
  float deadzone;    // 0..1, fraction of full scale ignored around centre
  float expo;        // 0 = linear, 1 = very soft near centre
  bool  invert;
};

class ForceAxis {
public:
  static constexpr int kMin    = 1;
  static constexpr int kCenter = 512;
  static constexpr int kMax    = 1023;

  ForceAxis();
  explicit ForceAxis(const ForceAxisConfig &initial);

  void begin();                                   // creates the mutex (call from setup())

  ForceAxisConfig config() const;                 // thread-safe copy
  void  setConfig(const ForceAxisConfig &c);      // replace all settings at once
  static ForceAxisConfig defaults();              // factory settings
  // Forces every field into a safe range (NaN / zero / huge values become sane ones).
  // setConfig() and setMaxCounts() already do this; it protects against bad flash data.
  static ForceAxisConfig sanitize(const ForceAxisConfig &c);
  static constexpr float kMinMaxCounts = 1000.0f;
  static constexpr float kMaxMaxCounts = 8388607.0f;   // 24-bit ADC full scale
  void  setMaxCounts(float counts);
  float adjustExpo(float delta);                  // clamps to 0..1, returns new value
  float adjustDeadzone(float delta);              // clamps to 0..0.3, returns new value
  bool  toggleInvert();                           // returns new state

  // Convert a filtered raw value to 1..1023 using current settings
  int compute(float filtered, long offset) const;
  static int compute(float filtered, long offset, const ForceAxisConfig &c);

private:
  void lock() const;
  void unlock() const;

  ForceAxisConfig _cfg;
  mutable SemaphoreHandle_t _mutex;
};
