#pragma once
#include <cstdint>
inline int stubGpio[40] = {0};   // último nivel escrito en cada pin
typedef int gpio_num_t; inline int gpio_set_level(gpio_num_t p, uint32_t v) { stubGpio[p] = (int)v; return 0; }
