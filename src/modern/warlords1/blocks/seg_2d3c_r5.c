#include <stdint.h>

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"

/* Board caption strip (segment 2d3c). */

/* 2d3c:0000. Set the drawing ink to 7 (display mode word 8716h zero) or 3, then fill the caption strip from
   (8, 167) to (632, 199) through fill_board_bounds (1c65:00fa), whose unused first argument is the word at
   ds:ad76. Returns 1. */
int16_t w1_clear_board_caption_strip(const uint8_t *display_mode, const uint8_t *strip_word)
{
    (void)W1C_CALL(w1c_set_active_drawing_ink_g2)(w1b_word(display_mode, 0, 0) == 0 ? 7 : 3);
    W1C_CALL(w1c_fill_board_bounds_g2)(w1b_word(strip_word, 0, 0), 8, 0xa7, 0x278, 199);
    return 1;
}
