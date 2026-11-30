#pragma once

#include "freertos/FreeRTOS.h"
#include "esp_timer.h"
#include <deque>
#include <vector>
#include <cstring>
#include <cstddef>
#include <cstdint>

struct TestQueue {
  size_t capacity;
  size_t itemSize;
  std::deque<std::vector<std::uint8_t>> items;
};

using QueueHandle_t = TestQueue*;

inline QueueHandle_t xQueueCreate(size_t length, size_t itemSize) {
  return new TestQueue{length, itemSize, {}};
}

inline void vQueueDelete(QueueHandle_t queue) {
  delete queue;
}

inline BaseType_t xQueueSend(QueueHandle_t queue, const void* item, TickType_t /*xTicksToWait*/) {
  if (queue->items.size() >= queue->capacity) {
    return pdFALSE;
  }
  std::vector<std::uint8_t> buf(queue->itemSize);
  std::memcpy(buf.data(), item, queue->itemSize);
  queue->items.push_back(std::move(buf));
  return pdTRUE;
}

inline BaseType_t xQueueReceive(QueueHandle_t queue, void* item, TickType_t xTicksToWait) {
  if (queue->items.empty()) {
    if (xTicksToWait != portMAX_DELAY) {
      testClockUs += static_cast<int64_t>(xTicksToWait) * 1000000 / configTICK_RATE_HZ;
    }
    return pdFALSE;
  }
  const auto& front = queue->items.front();
  std::memcpy(item, front.data(), front.size());
  queue->items.pop_front();
  return pdTRUE;
}

inline UBaseType_t uxQueueSpacesAvailable(QueueHandle_t queue) {
  return static_cast<UBaseType_t>(queue->capacity - queue->items.size());
}
