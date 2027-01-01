#ifndef BMP280_MATH_H
#define BMP280_MATH_H

#include <stdint.h>

typedef struct {
    uint16_t T1;
    int16_t  T2, T3;
    uint16_t P1;
    int16_t  P2, P3, P4, P5, P6, P7, P8, P9;
} bmp280_calib_t;


 /* Integer compensation based on Bosch BMP280 datasheet equations. */
static inline int32_t bmp280_temperature(const bmp280_calib_t *c, int32_t raw, int32_t *fine)
{
    int64_t delta = (raw >> 4) - c->T1;
    int64_t v1 = (((int64_t)(raw >> 3) - 2 * (int64_t)c->T1) * c->T2) >> 11;
    int64_t v2 = (((delta * delta) >> 12) * c->T3) >> 14;
    *fine = (int32_t)(v1 + v2);
    return (*fine * 5 + 128) >> 8;
}

static inline uint32_t bmp280_pressure(const bmp280_calib_t *c, int32_t raw, int32_t fine)
{
    if (!c->P1 || fine < -205000 || fine > 436000) return 0;
    int64_t v1 = (int64_t)fine - 128000;
    int64_t v2 = v1 * v1 * c->P6;
    v2 += v1 * c->P5 * 131072LL;
    v2 += (int64_t)c->P4 * 34359738368LL;
    v1 = ((v1 * v1 * c->P3) >> 8) + v1 * c->P2 * 4096LL;
    v1 += 140737488355328LL;
    if (v1 <= 0 || v1 > INT64_MAX / c->P1) return 0;
    v1 = (v1 * c->P1) >> 33;
    if (v1 <= 0) return 0;

    int64_t numerator = ((int64_t)1048576 - raw) * 2147483648LL - v2;
    if (numerator > INT64_MAX / 3125 || numerator < INT64_MIN / 3125) return 0;
    int64_t p = numerator * 3125 / v1;
    if (p < 0 || p > 15000000000LL) return 0;
    v1 = ((int64_t)c->P9 * (p >> 13) * (p >> 13)) >> 25;
    v2 = ((int64_t)c->P8 * p) >> 19;
    p = ((p + v1 + v2) >> 8) + (int64_t)c->P7 * 16;
    return p > 0 ? (uint32_t)(p / 256) : 0U;
}

#endif

