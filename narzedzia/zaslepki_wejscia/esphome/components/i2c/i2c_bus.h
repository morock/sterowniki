#pragma once
#include <cstddef>
#include <cstdint>
namespace esphome::i2c {
enum ErrorCode { ERROR_OK, ERROR_NOT_ACKNOWLEDGED, ERROR_TIMEOUT };
struct I2CBus {
  virtual ErrorCode write(uint8_t a, const uint8_t *d, size_t n) = 0;
  virtual ErrorCode read(uint8_t a, uint8_t *d, size_t n) = 0;
};
}  // namespace esphome::i2c
