#pragma once
#include <Arduino.h>
#include <FreeRTOS.h>
#include <task.h>

/*
  Create FreeRTOS tasks pinned to a chosen RP2040 core (SMP kernel).

    core 0 or 1  : the task may only run on that core
    core_task::kAny (255): no pinning, the scheduler picks any free core

  The task is pinned AT CREATION (xTaskCreateAffinitySet), so it never starts on the wrong core.
  That matters for the ADC tasks: attachInterrupt() registers the GPIO interrupt on the core that
  calls it, which must be the core the task is pinned to.

  If the kernel was built without core affinity (configUSE_CORE_AFFINITY != 1), tasks are created
  unpinned and pinned() returns false. The OLED SYSTEM page shows the core each task really runs on.
*/
namespace core_task {

constexpr uint8_t kAny = 255;

#if (configUSE_CORE_AFFINITY == 1)
constexpr bool kAffinityAvailable = true;
#else
constexpr bool kAffinityAvailable = false;
#endif

inline uint8_t currentCore() { return (uint8_t)rp2040.cpuid(); }

inline BaseType_t create(TaskFunction_t fn, const char *name, uint16_t stackWords, void *arg,
                         UBaseType_t priority, TaskHandle_t *handle, uint8_t core) {
#if (configUSE_CORE_AFFINITY == 1)
  if (core <= 1) {
    return xTaskCreateAffinitySet(fn, name, stackWords, arg, priority,
                                  (UBaseType_t)(1u << core), handle);
  }
#endif
  (void)core;
  return xTaskCreate(fn, name, stackWords, arg, priority, handle);
}

}  // namespace core_task
