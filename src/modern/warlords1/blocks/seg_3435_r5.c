#include <stdint.h>

#include "block_words.h"
#include "hooks_r5_g2.h"

/* Rectangles on the drawing context (segment 3435). A rectangle is four words: x, y, width, height. */

/* 3435:018a. The four edges: top and bottom rows (3486:0108 for x, y and y + height - 1, width long), then the
   left and right columns (3486:013a for x and x + width - 1, height long). */
void w1_outline_context_rectangle(const uint8_t *rectangle)
{
    const uint16_t x = w1b_word(rectangle, 0, 0), y = w1b_word(rectangle, 0, 2);
    const uint16_t width = w1b_word(rectangle, 0, 4), height = w1b_word(rectangle, 0, 6);

    W1C_CALL(w1c_context_hspan_g2)(x, y, width);
    W1C_CALL(w1c_context_hspan_g2)(x, (uint16_t)(y + height - 1u), width);
    W1C_CALL(w1c_context_vspan_g2)(x, y, height);
    W1C_CALL(w1c_context_vspan_g2)((uint16_t)(width + x - 1u), y, height);
}

/* 3435:01e6. One horizontal context span per row, y up to y + height (signed 16-bit compares, so a negative
   height or a wrapping sum draws nothing). */
void w1_fill_context_rectangle(const uint8_t *rectangle)
{
    const uint16_t x = w1b_word(rectangle, 0, 0), y = w1b_word(rectangle, 0, 2);
    const uint16_t width = w1b_word(rectangle, 0, 4), height = w1b_word(rectangle, 0, 6);
    int16_t row = (int16_t)y;

    if (row < (int16_t)(y + height)) {
        do {
            W1C_CALL(w1c_context_hspan_g2)(x, (uint16_t)row, width);
            row++;
        } while (row < (int16_t)(y + height));
    }
}
