#include <stdint.h>

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"

/* New game setup screen (segment 26d5). */

/* 26d5:0690. The right-hand panel: ink 7 (display mode word 8716h zero) or 0, the rectangle (408, 5, 224, 160)
   filled on the context (3435:01e6), then four blits (ds:a6b0) of rectangles of the setup picture 3eaeh, at
   y 162, to the screen picture 880eh. */
void w1_draw_new_game_setup_panel(const uint8_t *display_mode)
{
    uint64_t rectangle = 0;

    (void)W1C_CALL(w1c_set_active_drawing_ink_g2)(w1b_word(display_mode, 0, 0) == 0 ? 7 : 0);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0x198, 5, 0xe0, 0xa0);
    W1C_CALL(w1c_fill_context_rectangle_g2)(&rectangle);
    W1C_CALL(w1c_blit_g2)(0x3eae, 0, 0xa2, 0x40, 0x26, 0x880e, 0x1d8, 0x0c);
    W1C_CALL(w1c_blit_g2)(0x3eae, 0x40, 0xa2, 0x40, 0x26, 0x880e, 0x1d8, 0x2e);
    W1C_CALL(w1c_blit_g2)(0x3eae, 0x88, 0xa2, 0x58, 0x26, 0x880e, 0x1d4, 0x50);
    W1C_CALL(w1c_blit_g2)(0x3eae, 0xe0, 0xa2, 0x78, 0x26, 0x880e, 0x1d0, 0x76);
}
