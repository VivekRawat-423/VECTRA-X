#pragma once
#include <Arduino.h>
#include <FreeRTOS.h>
#include <task.h>
#include "ForceAxis.h"
#include "LoadCellTask.h"
#include "PotInput.h"
#include "CoreTask.h"

/*
  Serial command task (115200 baud) plus a 10 Hz status line for all axes.
    1..4  select which axis the settings commands apply to
    t     tare ALL axes (sticks untouched)
    m     set full-scale of the selected axis: push it as hard as you want = 100%, hold, send 'm'
    i     invert the selected axis
    +/-   raise / lower expo of the selected axis
    d/D   decrease / increase deadzone of the selected axis
    e     pot end points: send once, move every pot over its full travel, send again to apply
    E     reset pot end points to the config.h values
    (save to flash with SETUP + button 9; the console cannot save)
  Only this task touches Serial.
*/
class SerialConsole {
public:
  static constexpr uint8_t kMaxAxes = 4;

  SerialConsole();

  // Register an axis before begin(). Returns its index (0, 1, ...) or -1 if full.
  int  addAxis(const char *name, ForceAxis &axis, LoadCellTask &cell);
  void addPots(PotInput *pots, const bool *enabled, uint8_t count);   // before begin()
  bool begin(UBaseType_t priority = 1, uint16_t stackWords = 2048, uint8_t core = 255);

  // Called by the output task so the status line can show what is being sent
  void publish(uint8_t index, float delta, int axisValue);

private:
  struct Entry {
    const char    *name;
    ForceAxis     *axis;
    LoadCellTask  *cell;
    volatile float delta;
    volatile int   value;
  };

  static void taskEntry(void *self);
  void run();
  void handleChar(char c);
  bool handlePotChar(char c);
  void printPotEnds();

  Entry   _axes[kMaxAxes];
  uint8_t _count;
  uint8_t _selected;
  PotInput   *_pots;
  const bool *_potOn;
  uint8_t _potCount;
};
