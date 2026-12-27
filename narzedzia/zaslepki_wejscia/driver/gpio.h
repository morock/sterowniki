#pragma once
enum gpio_num_t { GPIO_NUM_16 = 16, GPIO_NUM_17 = 17, GPIO_NUM_35 = 35 };
enum { GPIO_MODE_INPUT, GPIO_PULLUP_ONLY, GPIO_FLOATING };
inline int gpio_get_level(gpio_num_t) { return 1; }
inline void gpio_reset_pin(gpio_num_t) {}
inline void gpio_set_direction(gpio_num_t, int) {}
inline void gpio_set_pull_mode(gpio_num_t, int) {}
