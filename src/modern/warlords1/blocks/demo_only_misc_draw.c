#include <stdint.h>

#include "block_hooks.h"
#include "block_io.h"
#include "block_words.h"

/* Demo 1.02 drawing helpers with no Retail C: a point setter, a sheet-cell copy, the context line and the
   planar picture pixel writer. */

/* Retail 3486:016c (blocks/seg_3486.c). */
void w1_swap_words(uint8_t *first, uint8_t *second);

/* Demo 1fb6:d800 (21 bytes). Stores x then y in the two words of `point` and returns its near address (given
   as `point_offset`, as for w1_set_rectangle_bounds). */
uint16_t w1_demo_set_point(uint8_t *point, uint16_t point_offset, uint16_t x, uint16_t y)
{
    w1b_put(point, 0, 0, x);
    w1b_put(point, 0, 2, y);
    return point_offset;
}

/* The picture rectangle copy the far pointer at DGROUP 99c0h holds (Demo 2fac:0f84): source picture, x, y,
   width, height, destination picture, x, y. */
W1C_CALLEE_HOOK(void, w1c_demo_copy_rectangle, (uint16_t source, uint16_t source_x, uint16_t source_y,
                                                uint16_t width, uint16_t height, uint16_t destination,
                                                uint16_t destination_x, uint16_t destination_y))

/* Demo 1000:58a0 (65 bytes). Copies cell `index` (72 by 8 pixels, x = 72*index on row 48) of the picture at
   DGROUP 0416h to the character cell (column, row) of the picture at 7cd4h, through the copy at 99c0h. */
void w1_demo_copy_sheet_cell_to_screen(uint16_t column, uint16_t row, uint16_t index)
{
    W1C_CALL(w1c_demo_copy_rectangle)(0x416, (uint16_t)(index * 0x48u), 0x30, 0x48, 8, 0x7cd4,
                                      (uint16_t)(column << 3), (uint16_t)(row << 3));
}

W1C_CALLEE_HOOK(void, w1c_demo_hide_pointer, (void))
W1C_CALLEE_HOOK(void, w1c_demo_restore_pointer, (void))
W1C_CALLEE_HOOK(void, w1c_demo_plot_ink, (int16_t x, int16_t y))
W1C_CALLEE_HOOK(void, w1c_demo_horizontal_span, (int16_t x, int16_t y, uint16_t length))
W1C_CALLEE_HOOK(void, w1c_demo_vertical_span, (int16_t x, int16_t y, uint16_t length))

static int16_t magnitude(int16_t value)
{
    return value < 0 ? (int16_t)(0u - (uint16_t)value) : value;
}

/* Demo 1fb6:dd06 (251 bytes). Draws a line in the current drawing context. The end points are swapped (by the
   word-swap routine) so x runs upwards; a vertical or horizontal line is one span. Otherwise each x from x0 to
   x1 plots one point, the pointer hidden meanwhile. The error term starts as `dy << (1 - dx)` (the source's
   `dy << 1 - dx`, the shift count taken modulo 32); a negative term adds 2*dy, else y steps towards y1 and the
   term adds 2*(dy - dx). */
void w1_demo_draw_context_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1)
{
    int16_t step, dx, dy, x, y;
    uint16_t error, straight, diagonal;
    uint8_t shift;

    if (x0 > x1) {
        w1_swap_words((uint8_t *)&x0, (uint8_t *)&x1);
        w1_swap_words((uint8_t *)&y0, (uint8_t *)&y1);
    }
    if (x0 == x1) {
        W1C_CALL(w1c_demo_vertical_span)(x0, y0 > y1 ? y1 : y0,
                                         (uint16_t)magnitude((int16_t)(uint16_t)((uint16_t)y0 - (uint16_t)y1)));
        return;
    }
    if (y0 == y1) {
        W1C_CALL(w1c_demo_horizontal_span)(x0, y0,
                                           (uint16_t)magnitude((int16_t)(uint16_t)((uint16_t)x0 - (uint16_t)x1)));
        return;
    }
    step = y1 > y0 ? 1 : -1;
    dx = (int16_t)(uint16_t)((uint16_t)x1 - (uint16_t)x0);
    dy = magnitude((int16_t)(uint16_t)((uint16_t)y1 - (uint16_t)y0));
    shift = (uint8_t)((uint8_t)(1u - (uint8_t)dx) & 31u);
    error = (uint16_t)((uint32_t)(uint16_t)dy << shift);
    diagonal = (uint16_t)(((uint16_t)dy - (uint16_t)dx) << 1);
    straight = (uint16_t)((uint16_t)dy << 1);
    x = x0;
    y = y0;
    W1C_CALL(w1c_demo_hide_pointer)();
    for (;;) {
        W1C_CALL(w1c_demo_plot_ink)(x, y);
        x = (int16_t)(uint16_t)((uint16_t)x + 1u);
        if (x > x1)
            break;
        if ((int16_t)error < 0) {
            error = (uint16_t)(error + straight);
        } else {
            y = (int16_t)(uint16_t)((uint16_t)y + (uint16_t)step);
            error = (uint16_t)(error + diagonal);
        }
    }
    W1C_CALL(w1c_demo_restore_pointer)();
}

W1C_CALLEE_HOOK(uint16_t, w1c_demo_select_plane, (int16_t plane))

/* Demo 2fac:0dd4 (217 bytes; the callback at DGROUP beb0h). A picture descriptor in DGROUP: height +6, row
   words +8, plane segments +0ah, plane count +18h, flags +1ah (bit 0: rows from `height` on continue in the
   descriptor at +1ch). For each plane it selects the plane (original 1fb6:f7ea), then sets or clears the bit of
   pixel (x, y) to that plane's bit of `color`. The byte is at row*words*2 + (x >> shift), with the byte at
   DGROUP aacch as the shift; the bit is 7 - (x & 7). */
void w1_demo_write_picture_pixel(const uint8_t *picture, int16_t x, int16_t y, uint16_t color, const uint8_t *shift)
{
    uint8_t mask = 1;
    uint8_t bit = (uint8_t)(7u - ((uint16_t)x & 7u));
    uint8_t keep = (uint8_t)~(uint8_t)(1u << bit);
    uint16_t count = picture[0x18];
    uint16_t plane;

    for (plane = 0; plane < count; ++plane) {
        const uint8_t *desc = picture;
        int16_t row = y;
        uint16_t offset, segment;
        uint8_t *pixel;

        W1C_CALL(w1c_demo_select_plane)((int16_t)plane);
        if ((picture[0x1a] & 1u) && !((int16_t)w1b_word(picture, 0, 6) > y)) {
            desc = (const uint8_t *)w1_near_pointer(w1b_word(picture, 0, 0x1c));
            row = (int16_t)(uint16_t)((uint16_t)y - w1b_word(picture, 0, 6));
        }
        offset = (uint16_t)((uint16_t)((int32_t)row * (int16_t)w1b_word(desc, 0, 8)) << 1);
        segment = w1b_word(desc, 0, (uint16_t)(0x0a + 2u * plane));
        offset = (uint16_t)(offset + (uint16_t)(int16_t)(x >> (shift[0] & 31u)));
        pixel = (uint8_t *)w1_dos_pointer(segment, offset);
        *pixel = (uint8_t)((*pixel & keep) | (uint8_t)(((color & mask) != 0 ? 1u : 0u) << bit));
        mask = (uint8_t)(mask << 1);
    }
}
