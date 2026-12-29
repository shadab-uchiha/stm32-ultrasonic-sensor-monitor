#include <assert.h>
#include "distance_math.h"
#include "bmp280_math.h"

int main(void)
{
    assert(echo_to_mm(5831U) == 1000);
    assert(echo_to_mm(2915U) == 500);
    assert(echo_to_mm(583U) == 100);
    assert(echo_to_mm(0U) == -1);
    assert(echo_to_mm(50000U) == -1);

    bmp280_calib_t c = {27504, 26435, -1000, 36477, -10685, 3024,
                        2855, 140, -7, 15500, -14600, 6000};
    int32_t fine;
    assert(bmp280_temperature(&c, 519888, &fine) == 2508);
    uint32_t pressure = bmp280_pressure(&c, 415148, fine);
    assert(pressure >= 100652 && pressure <= 100654);
    c.P1 = 0;
    assert(bmp280_pressure(&c, 415148, fine) == 0);
    return 0;
}

