#ifndef WARLORDS1_BATTLE_BACKDROP_H
#define WARLORDS1_BATTLE_BACKDROP_H

#include <stdint.h>

/* 1AE7:04D2 draw_battle_backdrop: the battle scene a human attack shows in the right-hand window,
 * built in the 224x160 picture DS:050A from COMBAT1.PCK and COMBAT2.PCK (through its mask). */
typedef struct {
    /* 3435:0020 then 34EF:0372: fill a rectangle of the scene. */
    void (*fill)(void *context, int16_t x, int16_t y, int16_t width, int16_t height, uint16_t ink);
    /* DS:A6B0: copy from COMBAT1. */
    void (*copy)(void *context, int16_t source_x, int16_t source_y, int16_t width, int16_t height,
                 int16_t x, int16_t y);
    /* DS:B7D8: copy from COMBAT2 where its mask is set. */
    void (*masked)(void *context, int16_t source_x, int16_t source_y, int16_t width, int16_t height,
                   int16_t x, int16_t y);
    /* 34EF:0070: the whole scene to the screen at (408, 5). */
    void (*show)(void *context);
} W1BackdropPainter;

/* The 59 words from DS:3396: defender portrait x and y (8 each), attacker portrait x and y
 * (8 each), banner x, y and height (9 each; the ninth is Lord Bane's second half). */
enum { W1_BACKDROP_TABLE_WORDS = 59 };
extern const int16_t w1_battle_backdrop_tables[W1_BACKDROP_TABLE_WORDS];

/* square_kind is the terrain class (DS:3934) of the battle square; kind_at gives the class of
 * any map square. x and y are the battle's map square, attacker and defender the two sides
 * (0..7). vga is DS:8716. Returns 1. */
int16_t w1_draw_battle_backdrop(const W1BackdropPainter *paint, void *context, const int16_t *tables,
                                int16_t square_kind, int16_t (*kind_at)(void *context, int16_t x, int16_t y),
                                int16_t x, int16_t y, int16_t attacker, int16_t defender,
                                int16_t defender_hidden, int vga);

#endif
