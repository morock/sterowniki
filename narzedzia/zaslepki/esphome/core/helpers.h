#pragma once
#include <cstdarg>
#include <cstdio>
#include <string>
namespace esphome { inline std::string str_sprintf(const char *f, ...) { char t[256]; va_list a; va_start(a, f); vsnprintf(t, sizeof(t), f, a); va_end(a); return t; } }
