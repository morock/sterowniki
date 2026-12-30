#pragma once
#include <cstdint>
extern uint64_t takty;  // 240 na us
namespace esphome {
inline void delayMicroseconds(uint32_t us) { takty += us * 240; }
inline void delay(uint32_t ms) { takty += ms * 240000ULL; }
inline uint32_t arch_get_cpu_cycle_count() { return takty += 20; }
inline uint32_t arch_get_cpu_freq_hz() { return 240000000; }
}
