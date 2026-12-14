#include "LoadCellTask.h"

LoadCellTask *LoadCellTask::s_instances[LoadCellTask::kMaxInstances] = {nullptr, nullptr};

LoadCellTask::LoadCellTask(HX717 &adc, const LoadCellTaskOptions &opt)
  : _adc(adc), _opt(opt), _queue(NULL), _handle(NULL), _slot(0xFF),
    _offset(0), _filtered(0), _tareRequest(false), _tareDone(false), _ready(false),
    _sampleCount(0), _busyUs(0), _core(255),
    _fault(0), _lastSampleMs(0), _everSampled(false), _tareWaiting(false) {}

bool LoadCellTask::begin() {
  // Claim a free interrupt slot
  for (uint8_t i = 0; i < kMaxInstances; i++) {
    if (s_instances[i] == nullptr) { s_instances[i] = this; _slot = i; break; }
  }
  if (_slot == 0xFF) return false;                      // more instances than kMaxInstances

  _queue = xQueueCreate(1, sizeof(float));
  if (_queue == NULL) return false;
  _tareRequest = true;                                  // auto-tare at startup
  return core_task::create(taskEntry, _opt.name, _opt.stackWords, this, _opt.priority, &_handle, _opt.core) == pdPASS;
}

void LoadCellTask::requestTare() { _tareRequest = true; }

uint8_t LoadCellTask::fault() const {
  uint8_t f = _fault;
  // Before the first sample, give the chip some time to start before calling it a fault
  const uint32_t now = millis();
  const bool started = _everSampled || now > 3000;
  if (started && (uint32_t)(now - _lastSampleMs) > _opt.staleMs) f |= FAULT_NO_SIGNAL;
  return f;
}

bool LoadCellTask::takeTareDone() {
  if (_tareDone) { _tareDone = false; return true; }
  return false;
}

bool LoadCellTask::waitSample(float &filtered, TickType_t ticks) {
  return xQueueReceive(_queue, &filtered, ticks) == pdTRUE;
}

// Runs in interrupt context when a DOUT pin falls (conversion ready)
void LoadCellTask::notifyFromIsr(uint8_t slot) {
  BaseType_t woken = pdFALSE;
  LoadCellTask *t = s_instances[slot];
  if (t != nullptr && t->_handle != NULL) {
    vTaskNotifyGiveFromISR(t->_handle, &woken);
  }
  portYIELD_FROM_ISR(woken);
}

void LoadCellTask::isr0() { notifyFromIsr(0); }
void LoadCellTask::isr1() { notifyFromIsr(1); }

void LoadCellTask::taskEntry(void *self) {
  static_cast<LoadCellTask *>(self)->run();
}

void LoadCellTask::run() {
  static void (*const isrTable[kMaxInstances])() = { isr0, isr1 };

  _adc.reset();
  vTaskDelay(pdMS_TO_TICKS(100));
  attachInterrupt(_adc.doutPin(), isrTable[_slot], FALLING);

  const long kSatLimit = 8388607 - 8;     // 24-bit ADC: within 8 counts of either end = saturated

  int    discard    = _opt.settleSamples;
  bool   haveSample = false;
  bool   taring     = false;
  int    tareCount  = 0;
  int    tareTries  = 0;
  double tareSum    = 0;
  long   tareMin    = 0, tareMax = 0;
  float  filtered   = 0;
  uint8_t  satCount  = 0;
  uint32_t sameCount = 0;
  long     lastRaw   = 0;
  bool     haveLast  = false;

  for (;;) {
    // Sleep until the ISR reports a sample, or time out
    uint32_t notified = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(_opt.timeoutMs));
    _core = core_task::currentCore();                   // for the OLED SYSTEM page

    if (notified == 0) {
      // DOUT never went low: chip stuck or powered down by noise -> reset it
      _adc.reset();
      discard = _opt.settleSamples;
      continue;
    }

    // Clocking the bits out also toggles DOUT and causes extra notifications.
    // Only read when DOUT is really low.
    if (!_adc.ready()) continue;

    uint32_t t0 = micros();
    long raw = _adc.readNow();
    ulTaskNotifyTake(pdTRUE, 0);                        // flush notifications from our own clocking

    if (discard > 0) { discard--; continue; }
    _sampleCount = _sampleCount + 1;
    _lastSampleMs = millis();             // a sample arrived (even a bad one): the chip is alive
    _everSampled  = true;

    // ---- signal checks ----
    if (raw >= kSatLimit || raw <= -kSatLimit - 1) { if (satCount < 255) satCount++; } else satCount = 0;
    if (haveLast && raw == lastRaw) { if (sameCount < 0xFFFFFFFFu) sameCount++; } else sameCount = 0;
    lastRaw  = raw;
    haveLast = true;

    uint8_t f = 0;
    if (satCount >= _opt.satSamples)                                   f |= FAULT_SATURATED;
    if (_opt.stuckSamples > 0 && sameCount >= _opt.stuckSamples)       f |= FAULT_STUCK;
    _fault = f;
    if (f != 0 || satCount > 0) {         // bad sample: keep it out of the filter and the tare
      haveSample = false;                 // restart the filter at the first good sample afterwards
      continue;
    }

    if (!haveSample) { filtered = (float)raw; haveSample = true; }
    filtered += _opt.smoothing * ((float)raw - filtered);
    _filtered = filtered;

    if (_tareRequest && !taring) {
      taring = true; tareCount = 0; tareSum = 0; tareTries = 0;
      _tareRequest = false;
    }
    if (taring) {
      if (tareCount == 0) { tareMin = raw; tareMax = raw; tareSum = 0; }   // first sample of a window
      if (raw < tareMin) tareMin = raw;
      if (raw > tareMax) tareMax = raw;
      tareSum += raw;
      if (++tareCount >= _opt.tareSamples) {
        const bool still = (_opt.tareMaxSpread <= 0.0f) || ((float)(tareMax - tareMin) <= _opt.tareMaxSpread);
        if (!still && ++tareTries < _opt.tareMaxRetries) {
          _tareWaiting = true;                          // stick is moving: try another window
          tareCount = 0;
        } else {
          float avg = (float)(tareSum / tareCount);
          _offset   = (long)avg;
          filtered  = avg;                              // restart the filter at the new zero
          _filtered = avg;
          taring    = false;
          _tareWaiting = false;
          _ready    = true;
          _tareDone = true;
        }
      }
    }

    // Hand the newest value to a consumer (overwrites if it hasn't read the last one)
    xQueueOverwrite(_queue, (const void *)&filtered);
    _busyUs = _busyUs + (micros() - t0);
  }
}
