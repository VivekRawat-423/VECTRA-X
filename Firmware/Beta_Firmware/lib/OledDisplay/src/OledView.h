#pragma once
#include <stdint.h>
#include <U8g2lib.h>

/*
  Everything the renderer needs, in plain data. oledRender() draws one page from it.
  It contains no hardware access, so the layouts can be tested on a PC.
*/
struct OledAxisView {
  char  name = 'X';
  float delta = 0;          // force above tare, raw counts
  float peak = 0;           // peak |delta| since reset, raw counts
  float maxCounts = 1;      // calibrated 100% value
  float deadzone = 0;       // 0..1
  float expo = 0;           // 0..1
  bool  invert = false;
};

struct OledView {
  uint8_t  page = 0;
  uint8_t  pageCount = 4;
  bool     setupActive = false;
  const char *message = nullptr;

  uint8_t  axisCount = 0;
  OledAxisView axis[2];
  float    countsPerKg = 0;         // 0 = unknown, kg is not shown

  uint8_t  cellFault[2] = {0, 0};   // FAULT_* bits per axis (1 no signal, 2 saturated, 4 stuck)
  bool     tareWait[2] = {false, false};

  uint32_t buttonsRaw = 0;
  uint32_t buttonEnableMask = 0xFFFFFFFFu;
  uint8_t  buttonsShown = 13;       // game buttons drawn as numbered boxes
  uint8_t  setupIndex = 13;         // drawn as "S"
  bool     buttonsEnabled = true;
  bool     encoderEnabled = true;
  int32_t  encCount = 0;
  int8_t   encDir = 0;
  bool     potEnabled[3] = {true, true, true};
  int      pot[3] = {0, 0, 0};      // 0..1023
  bool     potLearning = false;     // end-point learning running: show raw min-max instead of the value
  int      potRawMin[3] = {0, 0, 0};
  int      potRawMax[3] = {0, 0, 0};

  uint16_t hidHz = 0;
  uint16_t adcHz[2] = {0, 0};
  uint8_t  hidLoad = 0;             // % of one core
  uint8_t  cellLoad[2] = {0, 0};    // % of one core
  uint8_t  coreAdc[2] = {255, 255}; // core each ADC task runs on (255 = unknown)
  uint8_t  coreHid = 255;
  uint8_t  coreOled = 255;
  uint32_t uptimeSec = 0;
};

void oledRender(U8G2 &g, const OledView &v);
