#pragma once
#include <cstdio>
#include <string>
namespace esphome { template<typename... A> std::string str_sprintf(const char *f, A... a) { char b[200]; snprintf(b, sizeof b, f, a...); return b; } }
