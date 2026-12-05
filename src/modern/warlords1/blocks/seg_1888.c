#include <stdint.h>

#include "hooks_group2.h"

/* 1888:14da. Centre a panel of the given size in the 362 by 162 tactical area at (7, 4): the origin
   is ((362 - width) / 2 + 7, (162 - height) / 2 + 4) in 16-bit arithmetic (arithmetic shift), stored in the
   rectangle at 9f7ch through set_rectangle_bounds. */
void w1_center_board_panel_in_tactical_area(int16_t width, int16_t height, uint8_t *bounds)
{
    int16_t horizontal = (int16_t)(362 - width);
    int16_t vertical = (int16_t)(162 - height);
    uint16_t x = (uint16_t)((horizontal >> 1) + 7);
    uint16_t y = (uint16_t)((vertical >> 1) + 4);

    W1C_CALL(w1c_set_rectangle_bounds_g2)((uint64_t *)(void *)bounds, x, y, (uint16_t)width, (uint16_t)height);
}
