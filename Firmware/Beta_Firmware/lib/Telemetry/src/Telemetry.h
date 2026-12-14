#pragma once
#include <Arduino.h>

/*
  Live values shared between the output task (writer) and the OLED page (reader).
  Every field has a single writer, and all are 32 bit or smaller, so no locking is needed.
*/
struct Telemetry {
  // ---- written by the output task every cycle ----
  volatile uint32_t hidReports  = 0;       // USB reports sent
  volatile uint32_t hidBusyUs   = 0;       // microseconds the output task spent working
  volatile float    delta[2]    = {0, 0};  // force above tare, raw counts
  volatile float    peak[2]     = {0, 0};  // largest |delta| since reset, raw counts
  volatile int      axis[2]     = {512, 512};
  volatile int      pot[3]      = {0, 0, 0};
  volatile uint8_t  cellFault[2] = {0, 0};      // LoadCellTask::FAULT_* bits per axis, 0 = fine
  volatile bool     tareWait[2]  = {false, false};   // tare restarted: stick was moving
  volatile bool     potLearning = false;       // end-point learning is running
  volatile int      potRawMin[3] = {0, 0, 0};  // raw 12-bit min / max seen while learning
  volatile int      potRawMax[3] = {0, 0, 0};
  volatile uint32_t buttonsRaw  = 0;       // physical button state (before the setup menu)
  volatile int32_t  encCount    = 0;       // + per clockwise detent, - per counter-clockwise
  volatile int8_t   encDir      = 0;       // last direction: +1, -1, 0 = none yet
  volatile bool     setupActive = false;
  volatile uint8_t  coreHid     = 255;     // core the output task last ran on (255 = unknown)

  // ---- written once at startup ----
  uint32_t buttonEnableMask = 0xFFFFFFFFu;
  bool     potEnabled[3]    = {true, true, true};
  bool     encoderEnabled   = true;
  bool     buttonsEnabled   = true;

  void resetPeak() { peak[0] = 0; peak[1] = 0; }
};
