#include <stdint.h>
#include <string.h>

#include "block_io.h"
#include "block_words.h"
#include "city_orders.h"
#include "city_reinforcements.h"
#include "offensive_orders.h"
#include "production.h"
#include "savegame.h"

/* Block-form wrappers that let the checker run the rebuilt modern C (src/modern/warlords1) against the retail
   2.10 originals: each takes the original's DGROUP blocks, converts them to the modern structs (the city
   record is 100 bytes, the army record 24, laid out as the originals have them), calls the modern function
   and writes the results back in the original byte layout. */

static W1SavedGame legacy_game;
static W1ComputerContext legacy_ai;
static W1CityPlanning legacy_plan;
static W1Production legacy_world;
static W1Army legacy_armies[W1_ARMY_SLOTS];

/* 3947:0014: sequencer map mask for plane `plane` in one word OUT to 3C4h (index 2, mask 1 << plane in the
   high byte). The modern board_dos.c does this with the Watcom 16-bit arithmetic, where the product wraps from
   plane 8 on. Returns the word. */
uint16_t w1b_select_ega_write_plane(uint16_t plane)
{
    uint16_t reg = (uint16_t)((1u << (plane & 0x1fu)) * 256u + 2u);

    w1_port_out(0x3c4, reg, 2);
    return reg;
}

/* 1260:0442: INT 10h AX=1010h (set one DAC register): BX the register, DH red, CH green, CL blue. */
void w1b_set_vga_dac_color(uint16_t index, uint16_t red, uint16_t green, uint16_t blue)
{
    W1DosRegs regs = {0};

    regs.ax = 0x1010;
    regs.bx = index;
    regs.cx = (uint16_t)(((green & 0xffu) << 8) | (blue & 0xffu));
    regs.dx = (uint16_t)((red & 0xffu) << 8);
    w1_interrupt(0x10, &regs);
}

/* 1b90:03f0: the eight side counts (words at 20aeh) from the 80 city records at 4632h; returns 1. */
uint16_t w1b_count_owned_cities(const uint8_t *cities, uint8_t *counts)
{
    memcpy(legacy_game.production.cities, cities, sizeof legacy_game.production.cities);
    w1_count_owned_cities(&legacy_game);
    memcpy(counts, legacy_game.city_counts, sizeof legacy_game.city_counts);
    return 1;
}

/* 277d:0610: the pointer (x at 24a8h, y at 24aah) against the Stop and Continue arrival buttons. */
int16_t w1b_hit_test_vector_arrival_buttons(const uint8_t *pointer)
{
    return (int16_t)w1_hit_test_vector_arrival_buttons((int16_t)w1b_word(pointer, 0, 0),
                                                       (int16_t)w1b_word(pointer, 0, 2));
}

/* 29b2:1484: nonzero (1) when no available non-naval unit of the city has strength four or more; the modern
   predicate has the opposite sense. */
uint16_t w1b_capable_roster(int16_t city, const uint8_t *cities, const uint8_t *movement)
{
    W1ProductionCity record;
    int16_t table[16] = {0};

    memcpy(&record, cities + city * 100, sizeof record);
    memcpy(table, movement, 10 * sizeof table[0]);
    return (uint16_t)(capable_roster(&record, table, -1) ? 0 : 1);
}

/* 200c:000c: the reviewed city (word a07ch), the 80 city records (4632h), the active side (byte 7ea6h), the army
   count (acc8h) and the army records (segment word at 92fch) give the routes: departing units at a072h and
   a074h, arriving units at a07eh.. (two words per route), the destination at a08eh, the sources at a09ah.
   `routes` is the block from a072h to a0a2h; returns 1. */
uint16_t w1b_collect_vector_review_routes(uint8_t *routes, const uint8_t *cities, const uint8_t *side,
                                          const uint8_t *high_water, const uint8_t *armies)
{
    W1CityRoutes out;
    int16_t city = (int16_t)w1b_word(routes, 0xa072, 0xa07c);
    int16_t count = (int16_t)w1b_word(high_water, 0, 0);

    if (count > W1_ARMY_SLOTS) count = W1_ARMY_SLOTS;
    memcpy(legacy_world.cities, cities, sizeof legacy_world.cities);
    memcpy(legacy_armies, armies, (size_t)count * sizeof legacy_armies[0]);
    legacy_world.armies = legacy_armies;
    legacy_world.high_water = count;
    legacy_world.player = (int8_t)side[0];
    w1_collect_vector_review_routes(&legacy_world, city, &out);
    w1b_put(routes, 0xa072, 0xa08e, (uint16_t)out.destination);
    for (int row = 0; row < W1_INCOMING_ROUTES; ++row) {
        w1b_put(routes, 0xa072, (uint16_t)(0xa09a + 2 * row), (uint16_t)out.sources[row]);
        w1b_put(routes, 0xa072, (uint16_t)(0xa07e + 4 * row), (uint16_t)out.arriving_units[row][0]);
        w1b_put(routes, 0xa072, (uint16_t)(0xa080 + 4 * row), (uint16_t)out.arriving_units[row][1]);
    }
    w1b_put(routes, 0xa072, 0xa072, (uint16_t)out.departing_units[0]);
    w1b_put(routes, 0xa072, 0xa074, (uint16_t)out.departing_units[1]);
    return 1;
}

/* 27ed:1196: the city's target becomes `enemy`, its order word (afbeh + 2 * city) 5, and the assault unit is
   chosen (29b2:129e with preference -1); returns 1. The modern routine also copies the target into the
   computer context's own order table, which has no separate original memory. */
uint16_t w1b_start_city_assault(int16_t city, int16_t enemy, uint8_t *cities, const uint8_t *movement,
                                uint8_t *orders)
{
    memcpy(legacy_game.production.cities, cities, sizeof legacy_game.production.cities);
    memcpy(legacy_ai.movement, movement, sizeof legacy_ai.movement);
    memcpy(legacy_plan.orders, orders, sizeof legacy_plan.orders);
    w1_start_city_assault(&legacy_game, &legacy_ai, &legacy_plan, city, enemy);
    memcpy(cities, legacy_game.production.cities, sizeof legacy_game.production.cities);
    memcpy(orders, legacy_plan.orders, sizeof legacy_plan.orders);
    return 1;
}
