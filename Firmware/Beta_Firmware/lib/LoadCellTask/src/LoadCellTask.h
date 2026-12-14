#pragma once
#include <Arduino.h>
#include <FreeRTOS.h>
#include <task.h>
#include <queue.h>
#include "HX717.h"
#include "CoreTask.h"

/*
  FreeRTOS task that owns one HX717:
    - sleeps until the DOUT falling-edge interrupt says a sample is ready
    - reads it, discards the first few after start/reset, smooths it
    - performs tare on request
    - publishes the newest filtered value through a length-1 queue
    - resets the chip if no sample arrives within timeoutMs
    - watches the signal: fault() reports no signal, saturation and a frozen value, so the caller
      can stop using a dead sensor instead of holding its last reading
    - tare: if the readings move too much during the tare window (stick not at rest) the window is
      repeated, up to tareMaxRetries times, then accepted anyway

  Up to kMaxInstances instances are supported (one interrupt handler per slot).
  To allow more, add isr2(), isr3() ... and extend the table in LoadCellTask.cpp.
*/
struct LoadCellTaskOptions {
  const char *name          = "hx717"; // FreeRTOS task name (use a different one per instance)
  uint32_t    timeoutMs     = 50;      // no sample for this long -> reset chip
  float       smoothing     = 0.25f;   // exponential filter, higher = faster but noisier
  uint16_t    tareSamples   = 128;     // ~0.4 s at 320 Hz
  uint8_t     settleSamples = 16;      // discarded after power-up / reset
  uint32_t    staleMs       = 100;     // no sample for this long -> FAULT_NO_SIGNAL
  uint8_t     satSamples    = 3;       // this many saturated samples in a row -> FAULT_SATURATED
  uint32_t    stuckSamples  = 500;     // exactly the same raw value this many times -> FAULT_STUCK (0 = off)
  float       tareMaxSpread = 15000.0f; // max (highest - lowest) raw during a tare window (0 = off)
  uint8_t     tareMaxRetries = 12;     // tare windows tried before accepting anyway (~0.4 s each)
  UBaseType_t priority      = 3;
  uint16_t    stackWords    = 1024;    // words (4 bytes each)
  uint8_t     core          = 255;     // 0 or 1 = pin the task (and its interrupt) to that core, 255 = any
};

class LoadCellTask {
public:
  static constexpr uint8_t kMaxInstances = 2;

  explicit LoadCellTask(HX717 &adc, const LoadCellTaskOptions &opt = LoadCellTaskOptions());

  bool begin();                         // creates queue + task; auto-tare on startup

  void requestTare();                   // average the next tareSamples samples as the new zero
  bool takeTareDone();                  // true once after each completed tare

  // Block until a new filtered sample is available.
  bool waitSample(float &filtered, TickType_t ticks = portMAX_DELAY);

  // Fault bits, 0 = signal is fine. Check this before using filtered().
  static constexpr uint8_t FAULT_NO_SIGNAL = 1;   // no new samples (cable, power, chip)
  static constexpr uint8_t FAULT_SATURATED = 2;   // ADC at its limit (overload, open input)
  static constexpr uint8_t FAULT_STUCK     = 4;   // value frozen (a live cell always shows some noise)
  uint8_t fault() const;
  bool  tareWaiting() const { return _tareWaiting; }  // tare restarted because the stick was moving

  bool  ready() const    { return _ready; }       // true after the first tare
  long  offset() const   { return _offset; }
  float filtered() const { return _filtered; }    // newest filtered value (non-blocking)
  int   core() const     { return _core; }        // core the task last ran on (255 = not yet known)

  // Diagnostics (read-only, used by the OLED page)
  uint32_t sampleCount() const { return _sampleCount; }   // samples read since start
  uint32_t busyMicros()  const { return _busyUs; }        // microseconds spent processing samples

private:
  static void notifyFromIsr(uint8_t slot);
  static void isr0();
  static void isr1();
  static void taskEntry(void *self);
  void run();

  HX717 &_adc;
  LoadCellTaskOptions _opt;
  QueueHandle_t _queue;
  TaskHandle_t  _handle;
  uint8_t       _slot;

  volatile long  _offset;
  volatile float _filtered;
  volatile bool  _tareRequest;
  volatile bool  _tareDone;
  volatile bool  _ready;
  volatile uint32_t _sampleCount;
  volatile uint32_t _busyUs;
  volatile uint8_t  _core;
  volatile uint8_t  _fault;
  volatile uint32_t _lastSampleMs;
  volatile bool     _everSampled;
  volatile bool     _tareWaiting;

  static LoadCellTask *s_instances[kMaxInstances];
};
