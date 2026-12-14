#include <stdint.h>

#include "battle_backdrop.h"
#include "hooks_r10e.h"

/* Battle backdrop (segment 1ae7), round 10 batch e. The logic lives in the game's battle_backdrop.c;
   this block form only maps the original's memory and callees onto it. */

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

typedef struct {
    const uint8_t *types, *map;
    uint64_t rectangle;
} Backdrop;

static void fill(void *context, int16_t x, int16_t y, int16_t width, int16_t height, uint16_t ink)
{
    Backdrop *b = context;

    W1C_CALL(w1c_set_rectangle_bounds_g2)(&b->rectangle, (uint16_t)x, (uint16_t)y, (uint16_t)width, (uint16_t)height);
    W1C_CALL(w1c_fill_picture_rectangle_g2)(0x50a, &b->rectangle, ink);
}

static void copy(void *context, int16_t source_x, int16_t source_y, int16_t width, int16_t height, int16_t x, int16_t y)
{
    (void)context;
    W1C_CALL(w1c_pin_blit8_g1)(0x3c0, source_x, source_y, width, height, 0x50a, x, y);
}

static void masked(void *context, int16_t source_x, int16_t source_y, int16_t width, int16_t height, int16_t x,
                   int16_t y)
{
    (void)context;
    W1C_CALL(w1c_pin_blit11_g1)(0x3de, source_x, source_y, width, height, 0x50a, x, y, 0x4ce, source_x, source_y);
}

static void show(void *context)
{
    Backdrop *b = context;

    W1C_CALL(w1c_set_rectangle_bounds_g2)(&b->rectangle, 0, 0, 0xe0, 0xa0);
    W1C_CALL(w1c_copy_picture_to_window_g2)(0x50a, &b->rectangle, 0x198, 5);
}

/* The class (type table ds:3934, low 7 bits of the tile) of a square of segment 409dh (word 42h + 2 x + dah y). */
static int16_t kind_at(void *context, int16_t x, int16_t y)
{
    const Backdrop *b = context;
    uint16_t tile = word_at(b->map + (uint16_t)(0xda * y + 2 * x + 0x42));

    return (int16_t)word_at(b->types + (uint16_t)((tile & 0x7f) * 2));
}

/* 1ae7:04d2 draw_battle_backdrop. With ds:2472 set, 11a6:0388 runs first and 11a6:0452 last. The battle square
   is the tile word bbc2h; the attacker's x, side and y are bc16h, bc20h and bc26h (`battle` +0, +0xa, +0x10);
   the defender's side is 851ch; ds:8716 picks the inks; `tables` is the 59 words from ds:3396. Returns 1. */
int16_t w1_draw_battle_backdrop_r10e(int16_t defender_hidden, const uint8_t *flag, const uint8_t *square,
                                     const uint8_t *battle, const uint8_t *defender, const uint8_t *types,
                                     const uint8_t *map, const uint8_t *display, const uint8_t *tables)
{
    static const W1BackdropPainter paint = {fill, copy, masked, show};
    Backdrop b = {types, map, 0};
    int16_t words[W1_BACKDROP_TABLE_WORDS];
    int16_t square_kind = (int16_t)word_at(types + (uint16_t)((word_at(square) & 0x7f) * 2));

    for (int i = 0; i < W1_BACKDROP_TABLE_WORDS; ++i) {
        words[i] = (int16_t)word_at(tables + 2 * i);
    }
    if (word_at(flag) != 0) {
        W1C_CALL(w1c_world_step_11a6_0388_r9h)();
    }
    w1_draw_battle_backdrop(&paint, &b, words, square_kind, kind_at, (int16_t)word_at(battle),
                            (int16_t)word_at(battle + 0x10), (int16_t)word_at(battle + 0xa),
                            (int16_t)word_at(defender), defender_hidden, word_at(display) != 0);
    if (word_at(flag) != 0) {
        W1C_CALL(w1c_world_resume_r10e)();
    }
    return 1;
}
