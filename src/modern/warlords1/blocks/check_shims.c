/* Compare-DLL only (tools/build_compare_dll.py): block-form entries the checker calls where the game's
   modern C does not already take the original's arguments. Not part of the game build. */
#include <math.h>
#include <stdint.h>

#include "block_hooks.h"

/* lords_distance (3257:1b8f) with its runtime callee ms_c_abs (39e5:2c6a) run as the original code.
   The same arithmetic as w1_lords_distance in movement.c: the low words of the two squares are added
   before the sign test, then the x87 square root is truncated. */
W1C_CALLEE_HOOK(int16_t, w1c_ms_abs, (int16_t value))

int16_t w1c_lords_distance(int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    int32_t dx = W1C_CALL(w1c_ms_abs)((int16_t)(uint16_t)(x1 - x2));
    int32_t dy = W1C_CALL(w1c_ms_abs)((int16_t)(uint16_t)(y1 - y2));
    uint16_t sum = (uint16_t)((uint32_t)(dx * dx) + (uint32_t)(dy * dy));
    if (sum > INT16_MAX)
        return 10000;
    return (int16_t)sqrt((double)sum);
}
