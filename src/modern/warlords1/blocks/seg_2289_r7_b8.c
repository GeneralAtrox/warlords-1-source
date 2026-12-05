#include <stdint.h>

#include "hooks_r7_g8.h"

/* 2289:0653. Show the battle map effect (1a12:0bc0, original) at the attack's tile before a human attack or a
   neutral assault resolves. Returns 1. */
int16_t w1_show_attack_prelude(uint16_t x, uint16_t y)
{
    W1C_CALL(w1c_show_battle_map_effect_g8)(x, y);
    return 1;
}

/* 2289:090f. Redraw the tactical view (1a12:0214), then put the 64 by 20 picture of a ruin encounter over the hero's
   tile: the tile is (x - b712h, y - ad60h) in the viewport, its pixel position the words of the tables at 306eh (by
   column) and 3080h (by row); the source in picture 3fch is at (c0h, 7eh) for an arrival (flag zero) or (c0h, 92h)
   for a casualty, drawn through the mask picture 41ah at the same place onto the screen picture 50ah by the masked
   blit callback (ds:b7d8, 11 words). The viewport window picture 50ah is then covered from a 360 by 160 rectangle at
   (0,0) copied to (8,5) (3435:0020, 34ef:0070). Returns 1. `tables` is the block from 3060h (both tables). */
int16_t w1_show_ruin_encounter_overlay(int16_t x, int16_t y, int16_t flag, const uint8_t *origin_x,
                                       const uint8_t *origin_y, const uint8_t *tables)
{
    uint64_t rectangle = 0;
    uint16_t source_y = flag == 0 ? 0x7eu : 0x92u;
    uint16_t column = (uint16_t)(x - (int16_t)w1b_word(origin_x, 0, 0));
    uint16_t row = (uint16_t)(y - (int16_t)w1b_word(origin_y, 0, 0));

    (void)W1C_CALL(w1c_redraw_tactical_view_g5)();
    W1C_CALL(w1c_pin_blit11_g1)(0x3fc, 0xc0, source_y, 0x40, 0x14, 0x50a,
                                w1b_word(tables, 0x3060u, (uint16_t)(0x306eu + column * 2u)),
                                w1b_word(tables, 0x3060u, (uint16_t)(0x3080u + row * 2u)), 0x41a, 0xc0, source_y);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0, 0, 0x168, 0xa0);
    W1C_CALL(w1c_copy_picture_to_window_g2)(0x50a, &rectangle, 8, 5);
    return 1;
}
