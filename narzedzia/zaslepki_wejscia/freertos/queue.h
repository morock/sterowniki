#pragma once
#include <cstring>
#include <deque>
#include <vector>
struct Kolejka { size_t n; std::deque<std::vector<char>> k; };
using QueueHandle_t = Kolejka *;
inline QueueHandle_t xQueueCreate(int, size_t n) { return new Kolejka{n, {}}; }
inline int xQueueSend(QueueHandle_t q, const void *p, int) { const char *c = (const char *) p; q->k.emplace_back(c, c + q->n); return 1; }
inline int xQueueReceive(QueueHandle_t q, void *p, int) { if (q->k.empty()) return 0; memcpy(p, q->k.front().data(), q->n); q->k.pop_front(); return 1; }
