#pragma once
#include <cstdint>

enum class LedStatus : std::uint8_t {
  OFF = 0x00,
  ON = 0x01,
  CALIBRATING = 0x02,
};
