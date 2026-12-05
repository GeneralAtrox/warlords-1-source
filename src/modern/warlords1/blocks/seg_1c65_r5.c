#include <stdint.h>

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"

/* Board report helpers (segment 1c65). The checked stack frame each starts with (39e5:0264) has no effect. */

/* 1c65:00fa. Fill the rectangle between two corners: set_rectangle_bounds (3435:0020) for (x1, y1, x2 - x1, y2 - y1),
   then fill_context_rectangle (3435:01e6). The first argument is unused. */
void w1_fill_board_bounds(uint16_t unused, int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    uint64_t rectangle = 0;

    (void)unused;
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, (uint16_t)x1, (uint16_t)y1, (uint16_t)(x2 - x1),
                                               (uint16_t)(y2 - y1));
    W1C_CALL(w1c_fill_context_rectangle_g2)(&rectangle);
}
