#include "OledDisplay.h"
#include <Wire.h>

OledDisplay::OledDisplay(Telemetry &t)
  : _t(t), _u8g2(U8G2_R0, U8X8_PIN_NONE), _count(0), _menu(nullptr),
    _countsPerKg(0), _refreshMs(200), _page(0) {
  _axes[0] = _axes[1] = nullptr;
  _cells[0] = _cells[1] = nullptr;
}

bool OledDisplay::addAxis(ForceAxis &axis, LoadCellTask &cell) {
  if (_count >= 2) return false;
  _axes[_count]  = &axis;
  _cells[_count] = &cell;
  _count++;
  return true;
}

bool OledDisplay::begin(uint8_t sda, uint8_t scl, uint32_t i2cHz, uint16_t refreshMs,
                        UBaseType_t priority, uint16_t stackWords, uint8_t core) {
  _refreshMs = refreshMs;
  Wire.setSDA(sda);
  Wire.setSCL(scl);
  Wire.begin();
  Wire.setClock(i2cHz);
  _u8g2.begin();
  _u8g2.setBusClock(i2cHz);
  return core_task::create(taskEntry, "oled", stackWords, this, priority, NULL, core) == pdPASS;
}

void OledDisplay::taskEntry(void *self) {
  static_cast<OledDisplay *>(self)->run();
}

void OledDisplay::run() {
  // Rate / load statistics are computed once per second from counter differences
  uint32_t statT   = millis();
  uint32_t hid0    = _t.hidReports;
  uint32_t hidBusy0 = _t.hidBusyUs;
  uint32_t samples0[2] = {0, 0}, busy0[2] = {0, 0};
  for (uint8_t i = 0; i < _count; i++) { samples0[i] = _cells[i]->sampleCount(); busy0[i] = _cells[i]->busyMicros(); }

  uint16_t hidHz = 0, adcHz[2] = {0, 0};
  uint8_t  hidLoad = 0, cellLoad[2] = {0, 0};

  for (;;) {
    const uint32_t now = millis();

    if (now - statT >= 1000) {
      const uint32_t dtMs = now - statT;
      statT = now;

      uint32_t hid = _t.hidReports, hb = _t.hidBusyUs;
      hidHz = (uint16_t)((hid - hid0) * 1000UL / dtMs);
      uint32_t l = (hb - hidBusy0) / (dtMs * 10UL);        // busy us / (dt us) * 100
      hidLoad = (uint8_t)(l > 100 ? 100 : l);
      hid0 = hid; hidBusy0 = hb;

      for (uint8_t i = 0; i < _count; i++) {
        uint32_t s = _cells[i]->sampleCount(), b = _cells[i]->busyMicros();
        adcHz[i] = (uint16_t)((s - samples0[i]) * 1000UL / dtMs);
        uint32_t cl = (b - busy0[i]) / (dtMs * 10UL);
        cellLoad[i] = (uint8_t)(cl > 100 ? 100 : cl);
        samples0[i] = s; busy0[i] = b;
      }
    }

    OledView v;
    v.page = _page;
    v.pageCount = kPages;
    v.setupActive = _t.setupActive;
    v.message = _menu ? _menu->message(now) : nullptr;

    v.axisCount = _count;
    for (uint8_t i = 0; i < _count; i++) {
      ForceAxisConfig c = _axes[i]->config();
      v.axis[i].name      = (char)('X' + i);
      v.axis[i].delta     = _t.delta[i];
      v.axis[i].peak      = _t.peak[i];
      v.axis[i].maxCounts = c.maxCounts;
      v.axis[i].deadzone  = c.deadzone;
      v.axis[i].expo      = c.expo;
      v.axis[i].invert    = c.invert;
    }
    v.countsPerKg = _countsPerKg;

    v.buttonsRaw       = _t.buttonsRaw;
    v.buttonEnableMask = _t.buttonEnableMask;
    v.buttonsEnabled   = _t.buttonsEnabled;
    v.encoderEnabled   = _t.encoderEnabled;
    v.encCount         = _t.encCount;
    v.encDir           = _t.encDir;
    for (uint8_t i = 0; i < 3; i++) { v.potEnabled[i] = _t.potEnabled[i]; v.pot[i] = _t.pot[i];
                                      v.potRawMin[i] = _t.potRawMin[i]; v.potRawMax[i] = _t.potRawMax[i]; }
    v.potLearning = _t.potLearning;
    for (uint8_t i = 0; i < 2; i++) { v.cellFault[i] = _t.cellFault[i]; v.tareWait[i] = _t.tareWait[i]; }

    v.hidHz = hidHz;
    v.adcHz[0] = adcHz[0]; v.adcHz[1] = adcHz[1];
    v.hidLoad = hidLoad;
    v.cellLoad[0] = cellLoad[0]; v.cellLoad[1] = cellLoad[1];
    v.uptimeSec = now / 1000;
    for (uint8_t i = 0; i < _count; i++) v.coreAdc[i] = (uint8_t)_cells[i]->core();
    v.coreHid  = _t.coreHid;
    v.coreOled = core_task::currentCore();

    _u8g2.clearBuffer();
    oledRender(_u8g2, v);
    _u8g2.sendBuffer();                       // the slow part: about 25 ms of I2C at 400 kHz

    vTaskDelay(pdMS_TO_TICKS(_refreshMs));
  }
}
