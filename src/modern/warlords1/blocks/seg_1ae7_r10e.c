#include <stdint.h>

#include "hooks_r10e.h"

/* Battle backdrop (segment 1ae7), round 10 batch e. Block form from the disassembly. */

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

static uint16_t terrain_of(const uint8_t *types, uint16_t tile)
{
    return word_at(types + (uint16_t)((tile & 0x7f) * 2));
}

static void blit_cell(int16_t source_x, int16_t source_y, int16_t width, int16_t height, int16_t x, int16_t y)
{
    W1C_CALL(w1c_pin_blit11_g1)(0x3de, source_x, source_y, width, height, 0x50a, x, y, 0x4ce, source_x, source_y);
}

/* The banner (tables at 33d6h/33e8h/33fah, nine words each) of side `side` at x; side 7 adds the second
   half one entry on, below the first. */
static void draw_banner(const uint8_t *tables, int16_t side, int16_t x)
{
    const uint8_t *at = tables + (uint16_t)(side * 2);

    blit_cell((int16_t)word_at(at + 0x40), (int16_t)word_at(at + 0x52), 0x20, (int16_t)word_at(at + 0x64), x, 0xe);
    if (side == 7) {
        blit_cell((int16_t)word_at(at + 0x42), (int16_t)word_at(at + 0x54), 0x20, (int16_t)word_at(at + 0x66), x,
                  (int16_t)(word_at(at + 0x64) + 0xe));
    }
}

/* 1ae7:04d2 draw_battle_backdrop. With ds:2472 set, 11a6:0388 runs first and 11a6:0452 last. The
   battle square's terrain (tile word bbc2h of the segment in ds:92d8, low 7 bits into the type table
   ds:3934) of 2 or 3 is a sea or city battle; otherwise the 3x3 squares around (bc16h in ds:92da, bc26h in
   ds:92dc), clamped to the map (0..6ch, 0..9bh) of segment 409dh (word 42h + 2 x + dah y), are scanned:
   type 10, else 5, picks the far backdrop (si) and 4, else 5, the near one (cx). The picture 50ah is filled
   (ink 9 or 8 by ds:8716), the backdrop strips blitted through ds:a6b0 / ds:b7d8, the attacker's (side
   bc20h in ds:92de) and, when `defender_hidden` is 0, the defender's (side 851ch in ds:92d2) portrait and
   banner drawn, and the picture copied to the window at (198h, 5). Returns 1. */
int16_t w1_draw_battle_backdrop_r10e(int16_t defender_hidden, const uint8_t *flag, const uint8_t *square,
                                     const uint8_t *battle, const uint8_t *defender, const uint8_t *types,
                                     const uint8_t *map, const uint8_t *display, const uint8_t *tables)
{
    int16_t open_water = 0;
    int16_t far_kind = -1;
    int16_t near_kind = -1;
    uint64_t rectangle = 0;
    int16_t side;
    int16_t terrain = (int16_t)terrain_of(types, word_at(square));

    if (word_at(flag) != 0) {
        W1C_CALL(w1c_world_step_11a6_0388_r9h)();
    }
    if (terrain == 3 || terrain == 2) {
        open_water = 1;
    } else {
        int16_t x = (int16_t)word_at(battle);
        int16_t y = (int16_t)word_at(battle + 0x10);
        int16_t left = (int16_t)(x - 1 < 0 ? 0 : x - 1);
        int16_t top = (int16_t)(y - 1 < 0 ? 0 : y - 1);
        int16_t right = (int16_t)(x + 1 > 0x6c ? 0x6c : x + 1);
        int16_t bottom = (int16_t)(y + 1 > 0x9b ? 0x9b : y + 1);
        int16_t column;
        int16_t row;

        for (column = left; column <= right; ++column) {
            for (row = top; row <= bottom; ++row) {
                uint16_t kind = terrain_of(types, word_at(map + (uint16_t)(0xda * row + 2 * column + 0x42)));

                if (kind == 10) {
                    far_kind = 10;
                }
                if (kind == 5 && far_kind == -1) {
                    far_kind = 5;
                }
                if (kind == 4) {
                    near_kind = 4;
                }
                if (kind == 5 && near_kind == -1) {
                    near_kind = 5;
                }
            }
        }
    }
    W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0, 0, 0xe0, 0x70);
    W1C_CALL(w1c_fill_picture_rectangle_g2)(0x50a, &rectangle, word_at(display) == 0 ? 9 : 8);
    if (!open_water) {
        W1C_CALL(w1c_pin_blit8_g1)(0x3c0, 0, 0, 0xe0, 0x41, 0x50a, 0, 0x5f);
    } else {
        W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0, 0x70, 0xe0, 0x30);
        W1C_CALL(w1c_fill_picture_rectangle_g2)(0x50a, &rectangle, word_at(display) == 0 ? 3 : 9);
    }
    side = (int16_t)word_at(battle + 0xa);
    if (open_water) {
        W1C_CALL(w1c_pin_blit8_g1)(0x3c0, 0x1a0, 0, 0x3c, 0x2a, 0x50a, 0x1b, 0x63);
        W1C_CALL(w1c_pin_blit8_g1)(0x3c0, 0x1a0, 0, 0x3c, 0x2a, 0x50a, 0x82, 0x63);
    } else {
        if (far_kind == 5 || far_kind == 10) {
            W1C_CALL(w1c_pin_blit8_g1)(0x3c0, far_kind == 5 ? 0xe0 : 0x140, 1, 0x5d, 0x3f, 0x50a, 0x41, 0x3a);
        }
        if (near_kind == 4) {
            W1C_CALL(w1c_pin_blit11_g1)(0x3de, 0, 1, 0xe0, 0x1c, 0x50a, 0, 0x6a, 0x4ce, 0, 1);
        } else if (near_kind == 5) {
            W1C_CALL(w1c_pin_blit11_g1)(0x3de, 0xe0, 0, 0x68, 0x15, 0x50a, 0, 0x6a, 0x4ce, 0xe0, 0);
            W1C_CALL(w1c_pin_blit11_g1)(0x3de, 0xe0, 0, 0x68, 0x15, 0x50a, 0x10, 0x6a, 0x4ce, 0xe0, 0);
        }
        if (defender_hidden == 0) {
            const uint8_t *at = tables + (uint16_t)(word_at(defender) * 2);

            blit_cell((int16_t)word_at(at), (int16_t)word_at(at + 0x10), 0x60, 7, 0x41, 0x76);
            blit_cell(0xe0, 0x15, 0x60, 7, 0x41, 0x7d);
        }
        {
            const uint8_t *at = tables + (uint16_t)(side * 2);

            blit_cell((int16_t)word_at(at + 0x20), (int16_t)word_at(at + 0x30), 0xc0, 0xa, 0x13, 0x81);
        }
        blit_cell(0x148, 0x14, 0xc0, 0xa, 0x13, 0x8b);
    }
    draw_banner(tables, (int16_t)word_at(battle + 0xa), 0x18);
    if (defender_hidden == 0) {
        draw_banner(tables, (int16_t)word_at(defender), 0xa0);
    }
    W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0, 0, 0xe0, 0xa0);
    W1C_CALL(w1c_copy_picture_to_window_g2)(0x50a, &rectangle, 0x198, 5);
    if (word_at(flag) != 0) {
        W1C_CALL(w1c_world_resume_r10e)();
    }
    return 1;
}
