#include <stdint.h>
#include "block_edition.h"

#include "hooks_r10e.h"

/* Selection cursor (segment 19d8), round 10 batch e. Block form from the disassembly. */

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

/* 19d8:01bc draw_selection_cursor. Nothing while ds:2ff2 is set. The square (x, y) relative to the view's
   left/top (ds:b712/ad60) is the cell column 5 dx + 1, row 20 dy + 5; `frame` picks the source x
   (frame % 4 * 64) and y (frame / 4 * 20). With ds:8712 0 the cursor is masked-blitted through ds:b7d8 from
   picture 492h. Otherwise, when 19d8:0372 says the pointer is over the square, the pointer (17f0:0632) is
   hidden if the cell overlaps its shape (17f0:065e: width +4, height +6, hot spot ds:3012/3014), the
   retrace waited (366c:0006) and each of the ds:360 planes selected and drawn by 366c:0055 from the source
   word ds:352 (plane bit set in `planes`) or ds:354, stride ds:350, target [ds:8916]+8; then the pointer
   restored. */
void w1_draw_selection_cursor_r10e(int16_t x, int16_t y, int16_t frame, int16_t unused, uint16_t planes,
                                   const uint8_t *hidden, const uint8_t *left, const uint8_t *top,
                                   const uint8_t *mode, const uint8_t *plane_info, const uint8_t *hot_spot,
                                   const uint8_t *shape, const uint8_t *screen)
{
    int16_t column;
    int16_t row;
    int16_t source_x;
    int16_t source_y;
    int16_t offset;
#ifndef W1C_DEMO_102
    int16_t pointer_x = 0;
    int16_t pointer_y = 0;
    int16_t covered = 0;
#else
    (void)hot_spot;
    (void)shape;
#endif
    uint16_t bit = 1;
    uint16_t plane;

    (void)unused;
    if (word_at(hidden) != 0) {
        return;
    }
    column = (int16_t)(((int16_t)x - (int16_t)word_at(left)) * 5 + 1);
    row = (int16_t)(((int16_t)y - (int16_t)word_at(top)) * 0x14 + 5);
    source_x = (int16_t)((frame % 4) << 6);
    source_y = (int16_t)((frame / 4) * 0x14);
    if (word_at(mode) == 0) {
        W1C_CALL(w1c_pin_blit11_g1)(W1C_ADDR(0x492, 0x452), source_x, source_y, 0x20, 0x14, W1C_SCREEN, (int16_t)(column << 3), row, 0,
                                    0, 0);
        return;
    }
    if (W1C_CALL(w1c_pointer_over_square_r10e)(x, y) == 0) {
        return;
    }
    offset = (int16_t)((int16_t)(source_y * (int16_t)word_at(plane_info)) * 2 + (source_x >> 3));
#ifndef W1C_DEMO_102
    W1C_CALL(w1c_read_pointer_r10e)(&pointer_x, &pointer_y);
    W1C_CALL(w1c_pointer_shape_r10e)();
    if (pointer_x <= (int16_t)((column << 3) + (int16_t)word_at(hot_spot)) &&
        (int16_t)((column << 3) - (int16_t)word_at(shape + 4)) <= pointer_x &&
        pointer_y <= (int16_t)(row + (int16_t)word_at(hot_spot + 2)) &&
        (int16_t)(row - (int16_t)word_at(shape + 6)) <= pointer_y) {
        covered = 1;
    }
    if (covered) {
        W1C_CALL(w1c_hide_pointer_g2)();
    }
#endif
    W1C_CALL(w1c_wait_retrace_r10e)();
    for (plane = 0; plane < plane_info[0x10]; ++plane) {
        W1C_CALL(w1c_select_plane_r10e)(plane);
        W1C_CALL(w1c_plane_blit_r10e)(word_at(plane_info + ((bit & planes) == 0 ? 4 : 2)), (uint16_t)offset,
                                      word_at(plane_info), word_at(screen + 8), column, row, 3, 0x14,
                                      word_at(plane_info + 0x20), (uint16_t)offset, word_at(plane_info + 0x1e));
        bit <<= 1;
    }
#ifndef W1C_DEMO_102
    if (covered) {
        W1C_CALL(w1c_restore_pointer_g2)();
    }
#endif
}
