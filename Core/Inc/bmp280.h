#ifndef BMP280_H
#define BMP280_H
#include <stdint.h>
#include <stdbool.h>

bool bmp280_init(void);
bool bmp280_read(int32_t *temperature, uint32_t *pressure);
#endif
