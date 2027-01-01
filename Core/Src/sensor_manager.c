#include "sensor_manager.h"
#include "peripherals.h"
#include "display.h"
#include "bmp280.h"
#include <stdio.h>

static void int_to_str(int32_t val, char *buf)
{
    uint32_t n = val < 0 ? 0U - (uint32_t)val : (uint32_t)val;
    if (val < 0) *buf++ = '-';
    char reversed[10];
    unsigned count = 0;
    do {
        reversed[count++] = (char)('0' + n % 10U);
        n /= 10U;
    } while (n);
    while (count) *buf++ = reversed[--count];
    *buf = '\0';
}

static void show_distance(int32_t distance_mm, char *distance_text)
{
    char cm_text[12];

    if (distance_mm < 0) {
        fb_draw_string(0, 32, "Out of range");
        distance_text[0] = '\0';
        return;
    }

    int_to_str(distance_mm, distance_text);
    fb_draw_string(0, 32, distance_text);
    fb_draw_string(60, 32, "mm");

    int_to_str(distance_mm / 10, cm_text);
    fb_draw_string(0, 48, cm_text);
    fb_draw_string(60, 48, "cm");
}

static bool show_environment(void)
{
    int32_t temperature;
    uint32_t pressure;
    if (!bmp280_read(&temperature, &pressure)) return false;

    char line[32];
    snprintf(line, sizeof(line), "T:%ld C P:%lu hPa",
             (long)(temperature / 100), (unsigned long)(pressure / 100U));
    fb_draw_string(0, 56, line);
    uart_send_string(line);
    return true;
}

void sensor_report(sensor_manager *devices, uint32_t now, int32_t distance_mm)
{
    if (!devices->started || now - devices->last_retry >= 2000000U) {
        devices->started = true;
        devices->last_retry = now;
        if (!devices->oled_ok) devices->oled_ok = ssd1306_init();
        if (!devices->bmp_ok) devices->bmp_ok = bmp280_init();
    }
    char distance_text[12];
    fb_clear();
    fb_draw_string(0, 0, "SENSOR MONITOR");
    fb_draw_string(0, 16, "Distance:");
    show_distance(distance_mm, distance_text);

    if (!devices->bmp_ok || !show_environment()) {
        devices->bmp_ok = false;
        fb_draw_string(0, 56, "BMP280: NA");
        uart_send_string("BMP280:NA");
    }

    uart_send_string(" D:");
    uart_send_string(distance_text[0] ? distance_text : "NA");
    uart_send_string(distance_text[0] ? "mm\r\n" : "\r\n");

    if (devices->oled_ok) devices->oled_ok = ssd1306_refresh();
}
