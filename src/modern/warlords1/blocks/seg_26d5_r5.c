#include <stdint.h>
#include "block_edition.h"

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
    W1C_CALL(w1c_blit_g2)(W1C_ADDR(0x3eae, 0x3378), 0, 0xa2, 0x40, 0x26, W1C_SCREEN, 0x1d8, 0x0c);
    W1C_CALL(w1c_blit_g2)(W1C_ADDR(0x3eae, 0x3378), 0x40, 0xa2, 0x40, 0x26, W1C_SCREEN, 0x1d8, 0x2e);
    W1C_CALL(w1c_blit_g2)(W1C_ADDR(0x3eae, 0x3378), 0x88, 0xa2, 0x58, 0x26, W1C_SCREEN, 0x1d4, 0x50);
    W1C_CALL(w1c_blit_g2)(W1C_ADDR(0x3eae, 0x3378), 0xe0, 0xa2, 0x78, 0x26, W1C_SCREEN, 0x1d0, 0x76);
}

/* 26d5:03d4. One faction row of the setup screen: a 32 by 15 marker blit (ds:a6b0) of the setup picture 3eaeh to the
   screen 880eh at (word 3ede, row y word 3ee0 + 2 * row), then its label (3587:020e, 96 wide) at (word 3ecc, row y
   word 3ece + 2 * row). A row whose control word (7e86 + 2 * row) is 1 uses the marker at (3f00, 3f02) and the text
   at 3f3ch; any other uses difficulty d = word 7e96 + 2 * row: the marker at (3ef0 + 2d, 3ef8 + 2d) and the text
   whose address is the word at 3f04 + 2d. `ui` is the DGROUP block from 0x3ecc, `control` 0x7e86 and `difficulty`
   0x7e96 (each eight words). */
void w1_draw_faction_setup_row(int16_t row, const uint8_t *ui, const uint8_t *control, const uint8_t *difficulty)
{
    const uint16_t at = (uint16_t)(2 * row);
    uint16_t marker_x, marker_y, text;

    if (w1b_word(control, 0x7e86u, (uint16_t)(0x7e86u + at)) == 1) {
        marker_x = w1b_word(ui, 0x3eccu, 0x3f00u);
        marker_y = w1b_word(ui, 0x3eccu, 0x3f02u);
        text = W1C_ADDR(0x3f3cu, 0x3408u);
    } else {
        const uint16_t d2 = (uint16_t)(2u * w1b_word(difficulty, 0x7e96u, (uint16_t)(0x7e96u + at)));

        marker_x = w1b_word(ui, 0x3eccu, (uint16_t)(0x3ef0u + d2));
        marker_y = w1b_word(ui, 0x3eccu, (uint16_t)(0x3ef8u + d2));
        text = w1b_word(ui, 0x3eccu, (uint16_t)(W1C_ADDR(0x3f04u, 0x3f06u) + d2));
    }
    W1C_CALL(w1c_blit_g2)(W1C_ADDR(0x3eae, 0x3378), marker_x, marker_y, 0x20, 0x0f, W1C_SCREEN, w1b_word(ui, 0x3eccu, 0x3edeu),
                          w1b_word(ui, 0x3eccu, (uint16_t)(0x3ee0u + at)));
    (void)W1C_CALL(w1c_draw_label_field_g2)((int16_t)w1b_word(ui, 0x3eccu, 0x3eccu),
                                            (int16_t)w1b_word(ui, 0x3eccu, (uint16_t)(0x3eceu + at)), text, 0x60);
}
