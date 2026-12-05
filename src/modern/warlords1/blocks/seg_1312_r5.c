#include <stdint.h>

#include "hooks_group2.h"
#include "hooks_r5g1.h"

/* 1312:0ed8. Put the pointer inside a board button: the button's bounds (words +8, +a, +c, +e) become a
   rectangle in screen coordinates (the window origin added, 34b7:033c), the button's focus point (cached at +10
   and +12, filled with the bounds' middle when both are zero: 169c:026e) too (34b7:0308), and the pointer moves
   there unless it is already inside (17f0:0608). */
void w1_focus_pointer_on_board_button(uint8_t *button)
{
    uint64_t rectangle = 0;
    uint8_t point[4];
    uint32_t focus;

    W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, (uint16_t)(button[8] | ((uint16_t)button[9] << 8)),
                                          (uint16_t)(button[10] | ((uint16_t)button[11] << 8)),
                                          (uint16_t)(button[12] | ((uint16_t)button[13] << 8)),
                                          (uint16_t)(button[14] | ((uint16_t)button[15] << 8)));
    focus = W1C_CALL(w1c_default_button_focus_g1)(button);
    point[0] = (uint8_t)focus;
    point[1] = (uint8_t)(focus >> 8);
    point[2] = (uint8_t)(focus >> 16);
    point[3] = (uint8_t)(focus >> 24);
    W1C_CALL(w1c_window_rectangle_to_screen_g2)(&rectangle);
    W1C_CALL(w1c_window_point_to_screen_g1)(point);
    W1C_CALL(w1c_move_pointer_into_rectangle_g1)((uint8_t *)&rectangle,
                                                 (uint16_t)(point[0] | ((uint16_t)point[1] << 8)),
                                                 (uint16_t)(point[2] | ((uint16_t)point[3] << 8)));
}
