#include "warlords1.h"

#include <math.h>

int16_t w1_lords_direction(int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    if (x1 == x2) {
        if (y1 == y2)
            return 255;
        return y2 < y1 ? 0 : 4;
    }
    if (y1 == y2)
        return x2 < x1 ? 6 : 2;
    if (x2 < x1)
        return y2 < y1 ? 7 : 5;
    return y2 < y1 ? 1 : 3;
}

static int16_t signed_dos_word(uint16_t word)
{
    return word <= INT16_MAX ? (int16_t)word : (int16_t)((int32_t)word - 65536);
}

int16_t w1_lords_distance(int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    int32_t dx = w1_ms_abs(signed_dos_word((uint16_t)((int32_t)x1 - x2)));
    int32_t dy = w1_ms_abs(signed_dos_word((uint16_t)((int32_t)y1 - y2)));
    /* DOS adds the low words of two IMUL results before testing the sign. */
    uint16_t sum = (uint16_t)((uint32_t)(dx * dx) + (uint32_t)(dy * dy));
    if (sum > INT16_MAX)
        return 10000;
    return (int16_t)sqrt((double)sum);
}
