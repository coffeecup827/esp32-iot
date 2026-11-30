#pragma once
#include <cstddef>
#include <mutex>

struct LedCalibrationGate {
  std::mutex mutex;
  bool active {false};
  std::size_t pendingStops {0};
};
