/* 1AE7:04D2, moved here from blocks/seg_1ae7_r10e.c, which now wraps it for the checker. */
#include "battle_backdrop.h"

enum { DEFENDER_X = 0, DEFENDER_Y = 8, ATTACKER_X = 16, ATTACKER_Y = 24,
       BANNER_X = 32, BANNER_Y = 41, BANNER_HEIGHT = 50 };

const int16_t w1_battle_backdrop_tables[W1_BACKDROP_TABLE_WORDS] = {
    384, 384, 384, 384, 480, 480, 480, 480,
    32, 39, 46, 53, 32, 46, 39, 53,
    0, 192, 0, 0, 192, 328, 192, 328,
    30, 30, 40, 50, 40, 0, 50, 10,
    544, 576, 608, 576, 608, 608, 576, 544, 576,
    0, 0, 0, 20, 20, 41, 41, 19, 33,
    19, 19, 19, 19, 19, 19, 19, 13, 6
};

/* A side's banner at x; side 7 adds the second half, one entry on, below the first. */
static void draw_banner(const W1BackdropPainter *paint, void *context, const int16_t *t, int16_t side, int16_t x)
{
    paint->masked(context, t[BANNER_X + side], t[BANNER_Y + side], 0x20, t[BANNER_HEIGHT + side], x, 0xe);
    if (side == 7)
        paint->masked(context, t[BANNER_X + side + 1], t[BANNER_Y + side + 1], 0x20, t[BANNER_HEIGHT + side + 1],
                      x, (int16_t)(t[BANNER_HEIGHT + side] + 0xe));
}

int16_t w1_draw_battle_backdrop(const W1BackdropPainter *paint, void *context, const int16_t *t,
                                int16_t square_kind, int16_t (*kind_at)(void *context, int16_t x, int16_t y),
                                int16_t x, int16_t y, int16_t attacker, int16_t defender,
                                int16_t defender_hidden, int vga)
{
    int open_water = square_kind == 3 || square_kind == 2;
    int16_t far_kind = -1, near_kind = -1;
    if (!open_water) {
        /* The 3x3 squares around the battle, clamped to the map. A city (10), else 5, is the
         * far backdrop; 4, else 5, the near one. */
        int16_t left = (int16_t)(x - 1 < 0 ? 0 : x - 1), top = (int16_t)(y - 1 < 0 ? 0 : y - 1);
        int16_t right = (int16_t)(x + 1 > 0x6c ? 0x6c : x + 1);
        int16_t bottom = (int16_t)(y + 1 > 0x9b ? 0x9b : y + 1);
        for (int16_t column = left; column <= right; ++column) {
            for (int16_t row = top; row <= bottom; ++row) {
                int16_t kind = kind_at(context, column, row);
                if (kind == 10) far_kind = 10;
                if (kind == 5 && far_kind == -1) far_kind = 5;
                if (kind == 4) near_kind = 4;
                if (kind == 5 && near_kind == -1) near_kind = 5;
            }
        }
    }
    paint->fill(context, 0, 0, 0xe0, 0x70, vga ? 8 : 9);
    if (!open_water) paint->copy(context, 0, 0, 0xe0, 0x41, 0, 0x5f);
    else paint->fill(context, 0, 0x70, 0xe0, 0x30, vga ? 9 : 3);
    if (open_water) {
        paint->copy(context, 0x1a0, 0, 0x3c, 0x2a, 0x1b, 0x63);
        paint->copy(context, 0x1a0, 0, 0x3c, 0x2a, 0x82, 0x63);
    } else {
        if (far_kind == 5 || far_kind == 10)
            paint->copy(context, far_kind == 5 ? 0xe0 : 0x140, 1, 0x5d, 0x3f, 0x41, 0x3a);
        if (near_kind == 4) {
            paint->masked(context, 0, 1, 0xe0, 0x1c, 0, 0x6a);
        } else if (near_kind == 5) {
            paint->masked(context, 0xe0, 0, 0x68, 0x15, 0, 0x6a);
            paint->masked(context, 0xe0, 0, 0x68, 0x15, 0x10, 0x6a);
        }
        if (defender_hidden == 0) {
            paint->masked(context, t[DEFENDER_X + defender], t[DEFENDER_Y + defender], 0x60, 7, 0x41, 0x76);
            paint->masked(context, 0xe0, 0x15, 0x60, 7, 0x41, 0x7d);
        }
        paint->masked(context, t[ATTACKER_X + attacker], t[ATTACKER_Y + attacker], 0xc0, 0xa, 0x13, 0x81);
        paint->masked(context, 0x148, 0x14, 0xc0, 0xa, 0x13, 0x8b);
    }
    draw_banner(paint, context, t, attacker, 0x18);
    if (defender_hidden == 0) draw_banner(paint, context, t, defender, 0xa0);
    paint->show(context);
    return 1;
}
