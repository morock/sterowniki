#pragma once
#include <cstdint>
#define ESP_LOGI(...)
namespace esphome {
inline uint32_t zegar = 0;
inline uint32_t millis() { return zegar; }
inline int restartow = 0;
struct Application { void safe_reboot() { restartow++; } };
inline Application App;
template<typename... A> std::string str_sprintf(const char *f, A... a) { char b[200]; snprintf(b, sizeof(b), f, a...); return b; }
}
