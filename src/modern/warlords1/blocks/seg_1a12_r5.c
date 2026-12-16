#include <stdint.h>
#include "block_edition.h"

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"

/* Board tile drawing (segment 1a12). */

/* 1a12:0412. Redraw the visible tile (x, y): nothing (0) when it is outside the viewport words b712 (left), b6f6
   (right), ad60 (top), d1ca (bottom), signed. Otherwise the tile index t is the map word at 42h + 0DAh * y + 2 * x
   (in the map segment, ds:92ca) masked by 7Fh; the tile picture 50ah is built by one blit (ds:a6b0) of the 40 by 20
   cell of the scenery sheet 528h at (word 303ch + 2 * (word 3090h + 2t), word 305ah + 2 * (word 318ch + 2t)) to
   50ah at the screen position of the tile (words 306eh and 3080h indexed by x - left and y - top); the ground items
   (1a12:08da) and the armies (1a12:0536) of the tile are drawn; the cell's rectangle is set (3435:0020) and copied to
   the window at that position plus (8, 5) (34ef:0070). Returns 1. `tables` is the DGROUP block from 0x303c to 0x328f. */
int16_t w1_redraw_visible_tile(int16_t x, int16_t y, const uint8_t *left, const uint8_t *right, const uint8_t *top,
                               const uint8_t *bottom, const uint8_t *tables, const uint8_t *map)
{
    uint64_t rectangle = 0;
    uint16_t tile, column, row;

    if (x < (int16_t)w1b_word(left, 0, 0) || x > (int16_t)w1b_word(right, 0, 0) || y < (int16_t)w1b_word(top, 0, 0) ||
        y > (int16_t)w1b_word(bottom, 0, 0)) {
        return 0;
    }
    column = (uint16_t)((uint16_t)x - w1b_word(left, 0, 0));
    row = (uint16_t)((uint16_t)y - w1b_word(top, 0, 0));
    tile = (uint16_t)(2u * (w1b_word(map, 0, (uint16_t)(0xdau * (uint16_t)y + 2u * (uint16_t)x + 0x42u)) & 0x7fu));
    W1C_CALL(w1c_blit_g2)(W1C_TERRAIN,
                          w1b_word(tables, 0x303cu, (uint16_t)(0x303cu + 2u * w1b_word(tables, 0x303cu, (uint16_t)(0x3090u + tile)))),
                          w1b_word(tables, 0x303cu, (uint16_t)(0x305au + 2u * w1b_word(tables, 0x303cu, (uint16_t)(0x318cu + tile)))),
                          0x28, 0x14, W1C_TACTICAL, w1b_word(tables, 0x303cu, (uint16_t)(0x306eu + 2u * column)),
                          w1b_word(tables, 0x303cu, (uint16_t)(0x3080u + 2u * row)));
    (void)W1C_CALL(w1c_draw_ground_items_g2)(x, y);
    (void)W1C_CALL(w1c_draw_visible_armies_g2)(x, y);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, w1b_word(tables, 0x303cu, (uint16_t)(0x306eu + 2u * column)),
                                               w1b_word(tables, 0x303cu, (uint16_t)(0x3080u + 2u * row)), 0x28, 0x14);
    W1C_CALL(w1c_copy_picture_to_window_g2)(W1C_TACTICAL, &rectangle,
                                            (int16_t)(w1b_word(tables, 0x303cu, (uint16_t)(0x306eu + 2u * column)) + 8u),
                                            (int16_t)(w1b_word(tables, 0x303cu, (uint16_t)(0x3080u + 2u * row)) + 5u));
    return 1;
}
