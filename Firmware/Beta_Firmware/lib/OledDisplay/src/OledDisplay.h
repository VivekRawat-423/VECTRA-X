#pragma once
#include <Arduino.h>
#include <FreeRTOS.h>
#include <task.h>
#include <U8g2lib.h>
#include "ForceAxis.h"
#include "LoadCellTask.h"
#include "SetupMenu.h"
#include "Telemetry.h"
#include "OledView.h"
#include "CoreTask.h"

/*
  I2C OLED status display (128x64) running in its own low-priority FreeRTOS task.
  Pages (change page with SETUP + button 12):
    1 FORCE     live force bars and peak force per axis
    2 INPUTS    button / encoder / pot checker
    3 SYSTEM    HID rate, ADC rate, estimated CPU load
    4 SETTINGS  calibrated full-scale, deadzone, expo, invert

  Choose your display controller below. Most 0.96" modules are SSD1306,
  many 1.3" modules are SH1106.
*/
#define OLED_SSD1306
//#define OLED_SH1106

#if defined(OLED_SH1106)
  typedef U8G2_SH1106_128X64_NONAME_F_HW_I2C OledDevice;
#else
  typedef U8G2_SSD1306_128X64_NONAME_F_HW_I2C OledDevice;
#endif

class OledDisplay {
public:
  static constexpr uint8_t kPages = 4;

  explicit OledDisplay(Telemetry &t);

  bool addAxis(ForceAxis &axis, LoadCellTask &cell);   // up to 2, before begin()
  void setMessageSource(SetupMenu *menu) { _menu = menu; }
  void setCountsPerKg(float c) { _countsPerKg = c; }

  // Starts the I2C bus and the display task. sda/scl must be a valid I2C0 pair (GP0/GP1, ...).
  bool begin(uint8_t sda, uint8_t scl, uint32_t i2cHz = 400000, uint16_t refreshMs = 200,
             UBaseType_t priority = 1, uint16_t stackWords = 1536, uint8_t core = 255);

  void nextPage() { _page = (uint8_t)((_page + 1) % kPages); }

private:
  static void taskEntry(void *self);
  void run();

  Telemetry    &_t;
  OledDevice    _u8g2;
  ForceAxis    *_axes[2];
  LoadCellTask *_cells[2];
  uint8_t       _count;
  SetupMenu    *_menu;
  float         _countsPerKg;
  uint16_t      _refreshMs;
  volatile uint8_t _page;
};
