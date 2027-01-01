#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>

static unsigned calls, fail_at, payload_bytes;
static uint8_t commands[64], pixels[1024];

uint8_t i2c_write(uint8_t address, const uint8_t *data, uint8_t length)
{
    assert(address == 0x3c && length > 1);
    if (++calls == fail_at) return 1;
    if (data[0] == 0) {
        assert(calls <= sizeof(commands));
        commands[calls - 1] = data[1];
    } else {
        assert(data[0] == 0x40 && payload_bytes + length - 1 <= sizeof(pixels));
        memcpy(pixels + payload_bytes, data + 1, length - 1);
        payload_bytes += length - 1;
    }
    return 0;
}

/* Include monitored functions here */
int main(void)
{
    fail_at = 1;
    assert(!ssd1306_init());
    calls = fail_at = 0;
    assert(ssd1306_init());
    bool horizontal = false;
    for (unsigned i = 1; i < calls; ++i)
        if (commands[i-1] == 0x20 && commands[i] == 0) horizontal = true;
    assert(horizontal);
    fb_clear();
    fb_draw_string(127, 63, "AA");
    fb_draw_string(128, 63, "A");
    fb_draw_string(0, 64, "A");
    assert(ssd1306_refresh());
    assert(payload_bytes == 1024 && pixels[1023] != 0);
    for (unsigned i = 0; i < 1023; ++i) assert(pixels[i] == 0);
    calls = 0;
    fail_at = 7;
    assert(!ssd1306_refresh());
    return 0;
}
