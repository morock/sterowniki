// suma zastępcza (FNV), wystarczy do porównania
#pragma once
namespace esphome::md5 {
struct MD5Digest {
  uint64_t h = 0;
  void init() { h = 14695981039346656037ull; }
  void add(const uint8_t *d, size_t n) { while (n--) h = (h ^ *d++) * 1099511628211ull; }
  void calculate() {}
  void get_hex(char *t) { snprintf(t, 33, "%032llx", (unsigned long long) h); }
};
}
