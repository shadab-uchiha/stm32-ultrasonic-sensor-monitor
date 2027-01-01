#ifndef DISTANCE_MATH_H
#define DISTANCE_MATH_H

#include <stdint.h>

static inline int32_t echo_to_mm(uint32_t pulse_us)
{
    if (pulse_us > 38000U) return -1;
    uint32_t mm = (pulse_us * 343U + 1000U) / 2000U;
    return mm >= 20U && mm <= 4000U ? (int32_t)mm : -1;
}

#endif

