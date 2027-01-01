#ifndef SENSOR_MANAGER_H
#define SENSOR_MANAGER_H
#include <stdbool.h>
#include <stdint.h>
typedef struct {
    bool oled_ok, bmp_ok, started;
    uint32_t last_retry;
} sensor_manager;
void sensor_report(sensor_manager *devices, uint32_t now, int32_t distance_mm);
#endif
