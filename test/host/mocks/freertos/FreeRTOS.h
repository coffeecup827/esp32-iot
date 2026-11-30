#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>

using TickType_t = std::uint32_t;
using BaseType_t = int;
using UBaseType_t = unsigned int;

constexpr BaseType_t pdTRUE = 1;
constexpr BaseType_t pdFALSE = 0;
constexpr BaseType_t pdPASS = 1;
constexpr TickType_t portMAX_DELAY = std::numeric_limits<TickType_t>::max();
constexpr uint32_t configTICK_RATE_HZ = 100;

inline BaseType_t xTaskCreate(void (*taskFunction)(void*), const char* pcName,
                               uint32_t usStackDepth, void* pvParameters,
                               UBaseType_t uxPriority, void* pxCreatedTask) {
  (void)taskFunction;
  (void)pcName;
  (void)usStackDepth;
  (void)pvParameters;
  (void)uxPriority;
  (void)pxCreatedTask;
  return pdPASS;
}
