#ifndef ULTRASONIC_H
#define ULTRASONIC_H
#include <stdint.h>
#include <stdbool.h>

void hcsr04_init(void);
bool hcsr04_poll(uint32_t now, uint32_t *last, int32_t *distance);
#endif
