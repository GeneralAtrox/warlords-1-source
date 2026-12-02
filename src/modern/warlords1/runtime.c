#include "warlords1.h"

int16_t w1_ms_abs(int16_t value)
{
    if (value == INT16_MIN)
        return value;
    return value < 0 ? (int16_t)-value : value;
}

void w1_ms_srand(uint32_t *state, uint16_t seed)
{
    *state = seed;
}

uint16_t w1_ms_rand(uint32_t *state)
{
    *state = *state * UINT32_C(214013) + UINT32_C(2531011);
    return (uint16_t)((*state >> 16) & 0x7fff);
}
