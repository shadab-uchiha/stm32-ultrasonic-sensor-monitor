#include "bmp280.h"
#include "stm32l4xx.h"
#include "i2c.h"
#include "peripherals.h"
#include "bmp280_math.h"
#define BMP280_ADDR 0x76

static bmp280_calib_t bmp_calib;
static int32_t bmp_t_fine;

static bool bmp280_read_calib(void) {
    uint8_t b[24];
    if (i2c_read(BMP280_ADDR, 0x88, b, 24)) return false;

    bmp_calib.T1 = (uint16_t)(b[0]  | (b[1]  << 8));
    bmp_calib.T2 = (int16_t) (b[2]  | (b[3]  << 8));
    bmp_calib.T3 = (int16_t) (b[4]  | (b[5]  << 8));
    bmp_calib.P1 = (uint16_t)(b[6]  | (b[7]  << 8));
    bmp_calib.P2 = (int16_t) (b[8]  | (b[9]  << 8));
    bmp_calib.P3 = (int16_t) (b[10] | (b[11] << 8));
    bmp_calib.P4 = (int16_t) (b[12] | (b[13] << 8));
    bmp_calib.P5 = (int16_t) (b[14] | (b[15] << 8));
    bmp_calib.P6 = (int16_t) (b[16] | (b[17] << 8));
    bmp_calib.P7 = (int16_t) (b[18] | (b[19] << 8));
    bmp_calib.P8 = (int16_t) (b[20] | (b[21] << 8));
    bmp_calib.P9 = (int16_t) (b[22] | (b[23] << 8));
    return bmp_calib.T1 != 0 && bmp_calib.P1 != 0 && bmp_calib.T1 != 0xFFFFU && bmp_calib.P1 != 0xFFFFU;
}

bool bmp280_init(void)
{
    uint8_t id = 0, status;
    if (i2c_read(BMP280_ADDR, 0xD0, &id, 1) || id != 0x58) return false;
    uint32_t start = timer_us();
    do {
        if (i2c_read(BMP280_ADDR, 0xF3, &status, 1)) return false;
        if ((uint32_t)(timer_us() - start) >= 100000U) return false;
    } while (status & 1U);
    if (!bmp280_read_calib()) return false;

    const uint8_t sleep[] = {0xF4, 0x2C};
    const uint8_t config[] = {0xF5, 0x10};
    const uint8_t normal[] = {0xF4, 0x2F};
    if (i2c_write(BMP280_ADDR, sleep, 2)) return false;
    start = timer_us();
    do {
        if (i2c_read(BMP280_ADDR, 0xF3, &status, 1)) return false;
        if ((uint32_t)(timer_us() - start) >= 100000U) return false;
    } while (status & 8U);
    if (i2c_write(BMP280_ADDR, config, 2) ||
        i2c_write(BMP280_ADDR, normal, 2)) return false;
    delay_ms(50);
    return true;
}

static bool bmp280_read_raw(int32_t *raw_press, int32_t *raw_temp)
{
    uint8_t b[6];
    if (i2c_read(BMP280_ADDR, 0xF7, b, 6)) return false;
    *raw_press = ((int32_t)b[0] << 12) | ((int32_t)b[1] << 4) | (b[2] >> 4);
    *raw_temp = ((int32_t)b[3] << 12) | ((int32_t)b[4] << 4) | (b[5] >> 4);
    return *raw_press != 0x80000 && *raw_temp != 0x80000;
}

bool bmp280_read(int32_t *temperature, uint32_t *pressure)
{
    int32_t raw_pressure, raw_temperature;
    if (!bmp280_read_raw(&raw_pressure, &raw_temperature)) return false;
    *temperature = bmp280_temperature(&bmp_calib, raw_temperature, &bmp_t_fine);
    if (*temperature < -4000 || *temperature > 8500) return false;
    *pressure = bmp280_pressure(&bmp_calib, raw_pressure, bmp_t_fine);
    return *pressure >= 30000U && *pressure <= 110000U;
}
