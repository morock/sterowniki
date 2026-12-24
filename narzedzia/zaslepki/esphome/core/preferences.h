#pragma once
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
// pamięć ustawień, która przeżywa "restart" (nowy obiekt) w teście
namespace esphome {
inline std::map<uint32_t, std::string> flash;
struct ESPPreferenceObject {
  uint32_t k = 0;
  template<typename T> bool save(const T *x) { flash[k] = std::string((const char *) x, sizeof(T)); return true; }
  template<typename T> bool load(T *x) { auto i = flash.find(k); if (i == flash.end() || i->second.size() != sizeof(T)) return false; memcpy((void *) x, i->second.data(), sizeof(T)); return true; }
};
struct Prefs { template<typename T> ESPPreferenceObject make_preference(uint32_t k) { ESPPreferenceObject o; o.k = k; return o; } bool sync() { return true; } };
inline Prefs prefs_, *global_preferences = &prefs_;
}
