#pragma once
#include <cstdint>
namespace esphome { extern uint32_t zegar; inline uint32_t millis() { return zegar; } }
