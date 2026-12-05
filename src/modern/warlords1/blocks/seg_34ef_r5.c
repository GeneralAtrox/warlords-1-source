#include <stdint.h>

#include "block_words.h"
#include "hooks_r5_g2.h"

/* Drawing context helpers (segment 34ef). `dgroup` is the DGROUP block from 0xae2e: the active-context cell
   (a near pointer to the context record) and the context: +0 picture, +2 and +4 the x and y origin, +0x3a ink. */
#define W1_CELL 0xae2eu

static uint16_t context_field(const uint8_t *dgroup, uint16_t offset)
{
    const uint16_t context = w1b_word(dgroup, W1_CELL, W1_CELL);

    return w1b_word(dgroup, W1_CELL, (uint16_t)(context + offset));
}

/* 34ef:001e. Hide the board pointer, plot the context's ink at the point moved by the context origin through the
   plot callback (ds:cc84), restore the pointer. */
void w1_plot_context_point(int16_t x, int16_t y, const uint8_t *dgroup)
{
    W1C_CALL(w1c_hide_pointer_g2)();
    (void)W1C_CALL(w1c_plot_g2)(context_field(dgroup, 0), (uint16_t)(context_field(dgroup, 2) + (uint16_t)x),
                                (uint16_t)(context_field(dgroup, 4) + (uint16_t)y), context_field(dgroup, 0x3a));
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 34ef:004c. The same plot without hiding the pointer. */
void w1_plot_current_context_ink(int16_t x, int16_t y, const uint8_t *dgroup)
{
    (void)W1C_CALL(w1c_plot_g2)(context_field(dgroup, 0), (uint16_t)(context_field(dgroup, 2) + (uint16_t)x),
                                (uint16_t)(context_field(dgroup, 4) + (uint16_t)y), context_field(dgroup, 0x3a));
}

/* 34ef:0070. Hide the pointer, blit the source picture's rectangle (four words x y width height) to the
   context's picture at the position moved by the context origin through the blit callback (ds:a6b0), restore. */
void w1_copy_picture_to_window(uint16_t source, const uint8_t *rectangle, int16_t x, int16_t y,
                               const uint8_t *dgroup)
{
    W1C_CALL(w1c_hide_pointer_g2)();
    W1C_CALL(w1c_blit_g2)(source, w1b_word(rectangle, 0, 0), w1b_word(rectangle, 0, 2), w1b_word(rectangle, 0, 4),
                          w1b_word(rectangle, 0, 6), context_field(dgroup, 0),
                          (uint16_t)(context_field(dgroup, 2) + (uint16_t)x),
                          (uint16_t)(context_field(dgroup, 4) + (uint16_t)y));
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 34ef:0324. A copy of the rectangle with its first two words replaced by the context x and y origins, each plus the
   rectangle's own first word (the original adds x to both), xored onto the context picture (3845:04ea) in `ink`. */
void w1_forward_context_adjusted_rectangle(const uint8_t *rectangle, uint16_t ink, const uint8_t *dgroup)
{
    uint64_t local;
    uint8_t *bytes = (uint8_t *)&local;
    const uint16_t first = w1b_word(rectangle, 0, 0);

    for (int i = 0; i < 8; ++i) {
        bytes[i] = rectangle[i];
    }
    w1b_put(bytes, 0, 0, (uint16_t)(context_field(dgroup, 2) + first));
    w1b_put(bytes, 0, 2, (uint16_t)(context_field(dgroup, 4) + first));
    W1C_CALL(w1c_xor_rectangle_g2)(context_field(dgroup, 0), &local, ink);
}

/* 34ef:0372. Fill the rectangle on the picture with one horizontal span per row (3845:0b56), the same loop as
   fill_context_rectangle but on the given picture and without the context origin. */
void w1_fill_picture_rectangle(uint16_t picture, const uint8_t *rectangle, uint16_t ink)
{
    const uint16_t x = w1b_word(rectangle, 0, 0), y = w1b_word(rectangle, 0, 2);
    const uint16_t width = w1b_word(rectangle, 0, 4), height = w1b_word(rectangle, 0, 6);
    int16_t row = (int16_t)y;

    if (row < (int16_t)(y + height)) {
        do {
            W1C_CALL(w1c_hspan_g2)(picture, x, (uint16_t)row, width, ink);
            row++;
        } while (row < (int16_t)(y + height));
    }
}
