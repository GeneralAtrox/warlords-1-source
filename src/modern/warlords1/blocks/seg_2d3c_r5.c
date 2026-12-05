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

/* 2d3c:083a. A status message centred in the caption strip: for a non-null message, select the font (word at ds:25e6,
   34b7:0370), measure the text (3587:02e0, the rebuilt measure), clear the strip (2d3c:0000), then draw it at
   x = 320 - width / 2 (signed halving), y = 178 (3587:0138). Returns 1. `dgroup` is the block from 0xae2e. */
void w1_measure_bitmap_text(const uint8_t *text, uint8_t *width_out, uint8_t *height_out, const uint8_t *class_table,
                            const uint8_t *dgroup);

int16_t w1_draw_board_status_line(const uint8_t *message, const uint8_t *class_table, const uint8_t *dgroup,
                                  const uint8_t *font_word)
{
    uint8_t width[2], height[2];

    if (message != 0) {
        W1C_CALL(w1c_set_font_g2)(w1b_word(font_word, 0, 0));
        w1_measure_bitmap_text(message, width, height, class_table, dgroup);
        (void)W1C_CALL(w1c_clear_caption_strip_g2)();
        (void)W1C_CALL(w1c_draw_text_g2)((int16_t)(0x140 - (int16_t)w1b_word(width, 0, 0) / 2), 0xb2, (uint8_t *)message);
    }
    return 1;
}
