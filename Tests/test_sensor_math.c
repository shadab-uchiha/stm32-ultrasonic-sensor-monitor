#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <stdint.h>

/* Include monitored functions here */
int main(void)
{
    assert(captured_mm(10, 100, 5931, true, false) == 1000);
    assert(captured_mm(UINT32_MAX-100, UINT32_MAX-50, 532, true, false) == 100);
    assert(captured_mm(10, 100, 683, false, false) == -1);
    assert(captured_mm(10, 100, 683, true, true) == -1);
    assert(captured_mm(10, 30010, 30593, true, false) == -1);
    assert(captured_mm(10, 100, 38100, true, false) == -1);
    assert(captured_mm(10, 100, 90, true, false) == -1);
    /* HC-SR04 echo pulse to mm: nominal and boundary values */
    assert(echo_to_mm(5831U) == 1000);
    assert(echo_to_mm(2915U) == 500);
    assert(echo_to_mm(583U) == 100);
    assert(echo_to_mm(113U) == -1);   /* 19 mm -> below 20 mm minimum */
    assert(echo_to_mm(114U) == 20);   /* 20 mm -> minimum valid */
    assert(echo_to_mm(23326U) == 4000); /* 4000 mm -> maximum valid */
    assert(echo_to_mm(23327U) == -1); /* 4001 mm -> above 4000 mm maximum */
    assert(echo_to_mm(38000U) == -1);
    assert(echo_to_mm(38001U) == -1);
    assert(echo_to_mm(0U) == -1);
    assert(echo_to_mm(50000U) == -1);
    assert(echo_to_mm(UINT32_MAX) == -1);

    /* Bosch BMP280 datasheet reference compensation example */
    bmp280_calib_t c = {27504, 26435, -1000, 36477, -10685, 3024,
                        2855, 140, -7, 15500, -14600, 6000};
    int32_t fine;
    assert(bmp280_temperature(&c, 519888, &fine) == 2508);
    uint32_t pressure = bmp280_pressure(&c, 415148, fine);
    assert(pressure >= 100652 && pressure <= 100654);

    /* Pressure error and fine-temperature range guards */
    assert(bmp280_pressure(&c, 415148, -205001) == 0);
    assert(bmp280_pressure(&c, 415148, 436001) == 0);
    c.P1 = 0;
    assert(bmp280_pressure(&c, 415148, fine) == 0);
    return 0;
}
