#pragma once
#include <array>
#include <cstdint>

namespace rk {
using byte = std::uint8_t;
using word = std::uint16_t;
using ClockCount = std::uint64_t;
constexpr int clockHz = 1777778;
}
