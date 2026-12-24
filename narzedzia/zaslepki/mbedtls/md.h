#pragma once
#include <cstddef>
#include <cstdint>
struct mbedtls_md_info_t {};
enum { MBEDTLS_MD_SHA256 };
inline const mbedtls_md_info_t *mbedtls_md_info_from_type(int) { return nullptr; }
inline int mbedtls_md_hmac(const mbedtls_md_info_t *, const uint8_t *, size_t, const uint8_t *, size_t, uint8_t *) { return -1; }
