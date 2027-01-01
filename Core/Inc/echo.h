#ifndef ECHO_H
#define ECHO_H
#include <stdbool.h>
#include "distance_math.h"

typedef enum { ECHO_RISE, ECHO_FALL, ECHO_DONE } echo_phase;
typedef struct {
    echo_phase phase;
    uint32_t since;
    int32_t distance_mm;
} echo_sample;

static inline void echo_poll(echo_sample *sample, uint32_t now, bool high)
{
    uint32_t elapsed = now - sample->since;
    if (sample->phase == ECHO_RISE) {
        if (elapsed >= 30000U) sample->phase = ECHO_DONE;
        else if (high) {
            sample->since = now;
            sample->phase = ECHO_FALL;
        }
    } else if (sample->phase == ECHO_FALL) {
        if (elapsed >= 38000U) sample->phase = ECHO_DONE;
        else if (!high) {
            sample->distance_mm = echo_to_mm(elapsed);
            sample->phase = ECHO_DONE;
        }
    }
}
#endif
