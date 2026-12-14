#include <stdint.h>
#include <string.h>

#include "army.h"
#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_l2h.h"
#include "hooks_r10a.h"
#include "hooks_r5_g2.h"
#include "hooks_r7_g8.h"
#include "board_overlays.h"
#include "production.h"
#include "war_report.h"

/* Block-form wrappers (lane 4B, retail 2.10) over the live city production functions. The city table at ds:4632h
   has 100-byte records matching W1ProductionCity; the serial table is ds:6cc0h (ten words a city), the upkeep
   table ds:20beh, the port offsets are the 13 x words then 13 y words behind the segment word ds:9392h, the army
   pool (2000 records of 24 bytes, W1Army) is behind Ghidra segment 48f4h and the tile map behind 409dh (map words
   start at offset 42h, 109 a row of 0dah bytes). The side in turn is the word ds:7ea6h. */

#define ARMY_SEGMENT_P3C8 0x38f4u

_Static_assert(sizeof(W1ProductionCity) == 100, "city record");
_Static_assert(sizeof(W1Army) == 24, "army record");

static W1Production world_p3c8;

static void load_world_p3c8(const uint8_t *cities, const uint8_t *serials, const uint8_t *upkeep,
                            const uint8_t *ports, uint8_t *tiles, uint8_t *armies, const uint8_t *high_water,
                            const uint8_t *side)
{
    W1Production *world = &world_p3c8;

    memcpy(world->cities, cities, sizeof world->cities);
    memcpy(world->serials, serials, sizeof world->serials);
    memcpy(world->upkeep, upkeep, sizeof world->upkeep);
    memcpy(world->port_dx, ports, sizeof world->port_dx);
    memcpy(world->port_dy, ports + 0x1a, sizeof world->port_dy);
    world->armies = (W1Army *)(void *)armies;
    world->tiles = (uint16_t *)(void *)(tiles + 0x42);
    world->high_water = (int16_t)w1b_word(high_water, 0, 0);
    world->player = (int16_t)w1b_word(side, 0, 0);
}

/* 2f0e:1010. Builds the unit of a city's production: the first free army slot (2b32:027c in the original) takes
   the city's statistics, the serial, the upkeep and either the tile or the vector marker; a port unit moves to its
   dock tile first. Returns the army's far pointer, or null when the pool is full. */
uint32_t w1b_produce_city_unit(int16_t index, int16_t x, int16_t y, int16_t vector_city, uint8_t *cities,
                               uint8_t *serials, uint8_t *upkeep, const uint8_t *ports, uint8_t *tiles,
                               uint8_t *armies, uint8_t *high_water, const uint8_t *side)
{
    W1Production *world = &world_p3c8;
    W1Army *unit;

    load_world_p3c8(cities, serials, upkeep, ports, tiles, armies, high_water, side);
    unit = w1_produce_city_unit(world, index, x, y, vector_city);
    memcpy(cities, world->cities, sizeof world->cities);
    memcpy(serials, world->serials, sizeof world->serials);
    memcpy(upkeep, world->upkeep, sizeof world->upkeep);
    w1b_put(high_water, 0, 0, (uint16_t)world->high_water);
    if (!unit) return 0;
    return ((uint32_t)ARMY_SEGMENT_P3C8 << 16) | (uint16_t)((unit - world->armies) * 24);
}

/* 2e41:069c. The armies of a side counted (and, with `draw`, marked on the strategic map): the pointer is hidden
   first, the ink of the shadows is set (34ef:0000, 0 or the red of side 7), then every shadow pixel (34ef:001e),
   the side's ink and its dots; the count is of the side's armies. The records are behind the segment word ds:938ah
   (W1Army layout), the high-water word is ds:acc8h and the display mode word ds:8716h. */
static void dot_ink_p3c8(void *context, unsigned color)
{
    (void)context;
    (void)W1C_CALL(w1c_set_active_drawing_ink_g2)((int16_t)color);
}

static void dot_fill_p3c8(void *context, unsigned x, unsigned y, unsigned width, unsigned height)
{
    (void)context;
    for (unsigned dy = 0; dy < height; ++dy)
        for (unsigned dx = 0; dx < width; ++dx)
            W1C_CALL(w1c_plot_l2h)((int16_t)(x + dx), (int16_t)(y + dy));
}

int16_t w1b_draw_report_armies(int16_t side, int16_t draw, uint8_t *armies, const uint8_t *high_water,
                               const uint8_t *mode)
{
    static const W1ReportDotPainter painter = {dot_ink_p3c8, dot_fill_p3c8};
    int16_t count;

    world_p3c8.armies = (W1Army *)(void *)armies;
    world_p3c8.high_water = (int16_t)w1b_word(high_water, 0, 0);
    if (draw) W1C_CALL(w1c_hide_pointer_r10a)();
    count = w1_draw_report_armies_with(&painter, 0, draw != 0, &world_p3c8, side, w1b_word(mode, 0, 0) != 0);
    if (draw) W1C_CALL(w1c_restore_pointer_r10a)();
    return count;
}

/* 2e41:0856. The share of a side's cities producing (percent of its city count), and with `draw` the status
   markers (blits through the function pointer ds:a6b0h: source picture 3fch, destination 50ah) of every city of the
   side. Status words: ds:2322h (alive), ds:20aeh (city count) a word a side. */
static void production_marker_p3c8(void *context, unsigned sx, unsigned sy, unsigned width, unsigned height,
                                   unsigned x, unsigned y)
{
    (void)context;
    W1C_CALL(w1c_blit_g2)(0x3fc, (uint16_t)sx, (uint16_t)sy, (uint16_t)width, (uint16_t)height, 0x50a, (uint16_t)x,
                          (uint16_t)y);
}

static W1SavedGame game_p3c8;

int16_t w1b_draw_production_indicators(int16_t side, int16_t draw, const uint8_t *cities, const uint8_t *alive,
                                       const uint8_t *counts)
{
    memcpy(game_p3c8.production.cities, cities, sizeof game_p3c8.production.cities);
    for (int i = 0; i < 8; ++i) {
        game_p3c8.alive[i] = (int16_t)w1b_word(alive, 0, (uint16_t)(2 * i));
        game_p3c8.city_counts[i] = (int16_t)w1b_word(counts, 0, (uint16_t)(2 * i));
    }
    return w1_draw_production_indicators_with(production_marker_p3c8, 0, draw != 0, &game_p3c8, side);
}

/* 2f0e:11e4. The send-to-city map: the background is prepared (16c7:0150(0, 0), or the strategic map picture 32ah
   blitted into 50ah through the pointer ds:a6b0h when `copy`), the city record pointer ds:737eh is set to the given
   city (unless -1), then the live source and target markers (2e41:032c with the city record and its kind), the
   pointer is hidden, the picture shown (16c7:01ec, or 50ah blitted to the screen picture 880eh at (198h, 5)) and the
   pointer restored. The current city is the record ds:737eh points at; the side in turn is ds:7ea6h. */
static void vector_marker_p3c8(void *context, int city, int kind)
{
    (void)context;
    W1C_CALL(w1c_draw_strategic_map_g8)((uint16_t)(0x4632 + 100 * city), (uint16_t)kind);
}

void w1b_draw_city_vector_targets(int16_t city, int16_t copy, const uint8_t *cities, uint8_t *current,
                                  const uint8_t *side)
{
    W1Production *world = &world_p3c8;
    int index;

    if (!copy)
        W1C_CALL(w1c_prepare_review_r10a)(0, 0);
    else
        W1C_CALL(w1c_blit_g2)(0x32a, 0, 0, 0xe0, 0xa0, 0x50a, 0, 0);
    if (city != -1) w1b_put(current, 0, 0, (uint16_t)(0x4632 + 100 * city));
    memcpy(world->cities, cities, sizeof world->cities);
    world->player = (int16_t)w1b_word(side, 0, 0);
    index = (int16_t)(w1b_word(current, 0, 0) - 0x4632) / 100;
    w1_draw_city_vector_targets_with(world, index, vector_marker_p3c8, 0);
    W1C_CALL(w1c_hide_pointer_r10a)();
    if (!copy)
        W1C_CALL(w1c_finish_review_g8)();
    else
        W1C_CALL(w1c_blit_g2)(0x50a, 0, 0, 0xe0, 0xa0, 0x880e, 0x198, 5);
    W1C_CALL(w1c_restore_pointer_r10a)();
}
