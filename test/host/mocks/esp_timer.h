#pragma once

#include <cstdint>

inline std::int64_t testClockUs = 0;

inline std::int64_t esp_timer_get_time() {
  return testClockUs;
}
