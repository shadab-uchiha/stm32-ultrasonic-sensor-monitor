#pragma once
#include "distance_math.h"
#include <stdbool.h>

static inline int32_t captured_mm(uint32_t start, uint32_t rise, uint32_t fall,
                                  bool rising_seen, bool overcapture)
{
    if (!rising_seen || overcapture || rise - start >= 30000U ||
        fall - rise >= 38000U) return -1;
    return echo_to_mm(fall - rise);
}
