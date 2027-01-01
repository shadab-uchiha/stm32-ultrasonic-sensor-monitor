#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>

static char uart[128];
static unsigned bmp_attempts, oled_attempts, reads, frames;
static bool bmp_present, oled_present;

bool bmp280_init(void) { ++bmp_attempts; return bmp_present; }
bool bmp280_read(int32_t *temperature, uint32_t *pressure)
{
    ++reads;
    *temperature = 2508;
    *pressure = 100653;
    return bmp_present;
}
bool ssd1306_init(void) { ++oled_attempts; return oled_present; }
bool ssd1306_refresh(void) { ++frames; return oled_present; }
void fb_clear(void) { uart[0] = 0; }
void fb_draw_string(uint8_t x, uint8_t y, const char *str) { (void)x; (void)y; (void)str; }
void uart_send_string(const char *str)
{
    assert(strlen(uart) + strlen(str) < sizeof(uart));
    strcat(uart, str);
}

/* Include monitored functions here */
int main(void)
{
    sensor_manager devices = {0};
    uint32_t start = UINT32_MAX - 1000U;
    oled_present = true;
    sensor_report(&devices, start, 120);
    assert(strcmp(uart, "BMP280:NA D:120mm\r\n") == 0 && frames == 1 && reads == 0);
    bmp_present = true;
    oled_present = false;
    sensor_report(&devices, start + 1999999U, -1);
    assert(strcmp(uart, "BMP280:NA D:NA\r\n") == 0 && bmp_attempts == 1);
    sensor_report(&devices, start + 2000000U, 1000);
    assert(strcmp(uart, "T:25 C P:1006 hPa D:1000mm\r\n") == 0);
    assert(bmp_attempts == 2 && oled_attempts == 2 && !devices.oled_ok);
    bmp_present = false;
    sensor_report(&devices, start + 2100000U, 50);
    assert(!devices.bmp_ok && strcmp(uart, "BMP280:NA D:50mm\r\n") == 0);
    return 0;
}
