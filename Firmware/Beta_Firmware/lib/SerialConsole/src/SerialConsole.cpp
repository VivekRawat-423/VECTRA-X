#include "SerialConsole.h"
#include <math.h>

SerialConsole::SerialConsole() : _count(0), _selected(0), _pots(nullptr), _potOn(nullptr), _potCount(0) {
  for (uint8_t i = 0; i < kMaxAxes; i++) {
    _axes[i].name = ""; _axes[i].axis = nullptr; _axes[i].cell = nullptr;
    _axes[i].delta = 0; _axes[i].value = ForceAxis::kCenter;
  }
}

int SerialConsole::addAxis(const char *name, ForceAxis &axis, LoadCellTask &cell) {
  if (_count >= kMaxAxes) return -1;
  _axes[_count].name = name;
  _axes[_count].axis = &axis;
  _axes[_count].cell = &cell;
  return _count++;
}

void SerialConsole::addPots(PotInput *pots, const bool *enabled, uint8_t count) {
  _pots = pots; _potOn = enabled; _potCount = count;
}

void SerialConsole::printPotEnds() {
  const char *names = "ZRS";
  for (uint8_t i = 0; i < _potCount; i++) {
    if (_potOn[i]) Serial.printf("Pot %c: lo=%u hi=%u\n", names[i % 3], (unsigned)_pots[i].lo(), (unsigned)_pots[i].hi());
  }
}

// 'e' = start / finish end-point learning, 'E' = back to config.h values
bool SerialConsole::handlePotChar(char c) {
  if ((c != 'e' && c != 'E') || _potCount == 0) return false;
  const char *names = "ZRS";
  if (c == 'E') {
    for (uint8_t i = 0; i < _potCount; i++) { _pots[i].cancelLearn(); _pots[i].resetEnds(); }
    Serial.println("Pot end points reset to config.h values (not saved).");
    printPotEnds();
    return true;
  }
  bool learning = false;
  for (uint8_t i = 0; i < _potCount; i++) learning = learning || (_potOn[i] && _pots[i].learning());
  if (!learning) {
    for (uint8_t i = 0; i < _potCount; i++) if (_potOn[i]) _pots[i].startLearn();
    Serial.println("Pot end points: move every pot over its FULL travel, then send 'e' again.");
  } else {
    for (uint8_t i = 0; i < _potCount; i++) {
      if (!_potOn[i]) continue;
      if (_pots[i].finishLearn()) Serial.printf("Pot %c: new ends set.\n", names[i % 3]);
      else                        Serial.printf("Pot %c: barely moved, old ends kept.\n", names[i % 3]);
    }
    printPotEnds();
    Serial.println("Save to flash with SETUP + button 9.");
  }
  return true;
}

bool SerialConsole::begin(UBaseType_t priority, uint16_t stackWords, uint8_t core) {
  Serial.println("HX717 joystick starting. Do not touch the sticks, taring...");
  Serial.println("Commands: 1-4=select axis t=tare all m=full-scale i=invert +/-=expo d/D=deadzone e=pot ends E=reset pot ends");
  return core_task::create(taskEntry, "console", stackWords, this, priority, NULL, core) == pdPASS;
}

void SerialConsole::publish(uint8_t index, float delta, int axisValue) {
  if (index < _count) { _axes[index].delta = delta; _axes[index].value = axisValue; }
}

void SerialConsole::taskEntry(void *self) {
  static_cast<SerialConsole *>(self)->run();
}

void SerialConsole::handleChar(char c) {
  if (handlePotChar(c)) return;
  if (_count == 0) return;
  Entry &e = _axes[_selected];

  if (c >= '1' && c < '1' + _count) {
    _selected = c - '1';
    Serial.printf("Selected axis %s\n", _axes[_selected].name);
    return;
  }

  switch (c) {
    case 't':
      for (uint8_t i = 0; i < _count; i++) _axes[i].cell->requestTare();
      Serial.println("Taring all axes... keep the sticks untouched.");
      break;
    case 'm': {
      if (e.cell->fault() != 0) { Serial.printf("[%s] Sensor fault, cannot set full-scale.\n", e.name); break; }
      float d = fabsf(e.cell->filtered() - (float)e.cell->offset());
      if (d > 1000) {
        e.axis->setMaxCounts(d);
        Serial.printf("[%s] Full-scale set to %.0f counts\n", e.name, d);
      } else {
        Serial.printf("[%s] Push the stick first, then send 'm'.\n", e.name);
      }
      break;
    }
    case 'i':
      Serial.printf("[%s] Invert: %s\n", e.name, e.axis->toggleInvert() ? "ON" : "OFF");
      break;
    case '+': Serial.printf("[%s] Expo: %.2f\n",     e.name, e.axis->adjustExpo(+0.05f));     break;
    case '-': Serial.printf("[%s] Expo: %.2f\n",     e.name, e.axis->adjustExpo(-0.05f));     break;
    case 'd': Serial.printf("[%s] Deadzone: %.2f\n", e.name, e.axis->adjustDeadzone(-0.01f)); break;
    case 'D': Serial.printf("[%s] Deadzone: %.2f\n", e.name, e.axis->adjustDeadzone(+0.01f)); break;
    default: break;
  }
}

void SerialConsole::run() {
  uint32_t lastPrint = 0;
  uint8_t  lastFault[8] = {0};
  bool     lastWait[8]  = {false};
  for (;;) {
    while (Serial.available()) handleChar((char)Serial.read());

    // Report sensor problems when they start or stop
    for (uint8_t i = 0; i < _count && i < 8; i++) {
      const uint8_t f = _axes[i].cell->fault();
      if (f != lastFault[i]) {
        lastFault[i] = f;
        if (f == 0) Serial.printf("[%s] Sensor OK again.\n", _axes[i].name);
        else Serial.printf("[%s] SENSOR FAULT:%s%s%s -> axis held at centre\n", _axes[i].name,
                           (f & LoadCellTask::FAULT_NO_SIGNAL) ? " no signal" : "",
                           (f & LoadCellTask::FAULT_SATURATED) ? " saturated" : "",
                           (f & LoadCellTask::FAULT_STUCK)     ? " stuck value" : "");
      }
      const bool w = _axes[i].cell->tareWaiting();
      if (w && !lastWait[i]) Serial.printf("[%s] Tare waiting: stick is moving, keep it still.\n", _axes[i].name);
      lastWait[i] = w;
    }

    for (uint8_t i = 0; i < _count; i++) {
      if (_axes[i].cell->takeTareDone()) {
        Serial.printf("[%s] Tare done. Offset = %ld\n", _axes[i].name, _axes[i].cell->offset());
      }
    }

    if (millis() - lastPrint >= 100) {
      lastPrint = millis();
      bool allReady = (_count > 0);
      for (uint8_t i = 0; i < _count; i++) allReady = allReady && _axes[i].cell->ready();
      if (allReady) {
        for (uint8_t i = 0; i < _count; i++) {
          Serial.printf("%s: d=%8.0f a=%4d   ", _axes[i].name, (float)_axes[i].delta, (int)_axes[i].value);
        }
        Serial.println();
      }
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}
