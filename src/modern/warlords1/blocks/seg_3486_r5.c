#include <stdint.h>

#include "block_words.h"
#include "hooks_r5_g2.h"

/* Spans on the drawing context's picture (segment 3486). `dgroup` is the DGROUP block from 0xae2e (active-context
   cell, then the context: +0 picture, +2 and +4 origin, +0x3a ink). The pointer is hidden around the draw. */
#define W1_CELL 0xae2eu

static uint16_t context_field(const uint8_t *dgroup, uint16_t offset)
{
    const uint16_t context = w1b_word(dgroup, W1_CELL, W1_CELL);

    return w1b_word(dgroup, W1_CELL, (uint16_t)(context + offset));
}

/* 3486:0108. A horizontal span of `length` pixels from (x, y) moved by the context origin (3845:0b56). */
void w1_draw_context_horizontal_span(int16_t x, int16_t y, uint16_t length, const uint8_t *dgroup)
{
    W1C_CALL(w1c_hide_pointer_g2)();
    W1C_CALL(w1c_hspan_g2)(context_field(dgroup, 0), (uint16_t)(context_field(dgroup, 2) + (uint16_t)x),
                           (uint16_t)(context_field(dgroup, 4) + (uint16_t)y), length, context_field(dgroup, 0x3a));
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 3486:013a. The vertical span (3845:0e04). */
void w1_draw_context_vertical_span(int16_t x, int16_t y, uint16_t length, const uint8_t *dgroup)
{
    W1C_CALL(w1c_hide_pointer_g2)();
    W1C_CALL(w1c_vspan_g2)(context_field(dgroup, 0), (uint16_t)(context_field(dgroup, 2) + (uint16_t)x),
                           (uint16_t)(context_field(dgroup, 4) + (uint16_t)y), length, context_field(dgroup, 0x3a));
    W1C_CALL(w1c_restore_pointer_g2)();
}
