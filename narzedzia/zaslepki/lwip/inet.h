#pragma once
#include <arpa/inet.h>
#define inet_ntoa_r(a, t, n) inet_ntop(AF_INET, &(a), t, n)
