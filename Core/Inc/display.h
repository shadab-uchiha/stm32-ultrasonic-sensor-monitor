#ifndef DISPLAY_H
#define DISPLAY_H
#include <stdint.h>
#include <stdbool.h>

bool ssd1306_init(void);
bool ssd1306_refresh(void);
void fb_clear(void);
void fb_draw_string(uint8_t x, uint8_t y, const char *str);
#endif
