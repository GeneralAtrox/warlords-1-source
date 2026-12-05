#include <stdint.h>
#include <string.h>

#include "block_io.h"
#include "block_words.h"
#include "city_orders.h"
#include "hero_roster.h"
#include "hooks_r5_g2.h"
#include "hooks_r7_g7.h"
#include "production.h"
#include "savegame.h"
#include "vector_review.h"
#include "warlords1.h"

/* Block-form wrappers (legacy list 2d, retail 2.10) over the rebuilt modern vector-dialog, production and report
   functions. The 80 city records at ds:4632h are 100 bytes each and match W1ProductionCity byte for byte; the
   army records (24 bytes) match W1Army. */

static W1Production vector_world;

/* 200c:0dda. Sets the reviewed city (word ds:a07ch) to the side's city nearest the board focus (ds:af00h,
   ds:af04h), -1 without one; returns 1 when there is a city. */
uint16_t w1b_find_initial_vector_dialog_city(const uint8_t *cities, const uint8_t *side, const uint8_t *focus_x,
                                             const uint8_t *focus_y, uint8_t *selected)
{
    int16_t nearest;

    memcpy(vector_world.cities, cities, sizeof vector_world.cities);
    vector_world.player = (int8_t)side[0];
    nearest = w1_find_initial_vector_dialog_city(&vector_world, (int16_t)w1b_word(focus_x, 0, 0),
                                                 (int16_t)w1b_word(focus_y, 0, 0));
    w1b_put(selected, 0, 0, (uint16_t)nearest);
    return nearest >= 0 ? 1 : 0;
}

/* 200c:13f4. Starts production of the unit type in slot ds:a07ah of the type table at ds:a06ah in the reviewed city
   (word ds:a07ch), paying its cost from the side's gold (word at ds:20e0h + 20 * side); `destination` is the
   target city or -1. Nothing happens when the gold is short. */
void w1b_set_production_order(int16_t destination, uint8_t *cities, const uint8_t *selected, const uint8_t *slot,
                              const uint8_t *types, const uint8_t *side, uint8_t *players)
{
    int16_t type = (int16_t)w1b_word(types, 0, (uint16_t)(2 * w1b_word(slot, 0, 0)));
    uint8_t *gold_cell = players + 20 * w1b_word(side, 0, 0);
    int16_t gold = (int16_t)w1b_word(gold_cell, 0, 0);

    memcpy(vector_world.cities, cities, sizeof vector_world.cities);
    w1_set_production_order(&vector_world, (int16_t)w1b_word(selected, 0, 0), type, destination, &gold);
    memcpy(cities, vector_world.cities, sizeof vector_world.cities);
    w1b_put(gold_cell, 0, 0, (uint16_t)gold);
}

/* 200c:1492. Lists the side's heroes (type 15) among the first `count` army records: the number found at
   ds:a0d0h and the slots, northwest first and then by nearest neighbour, at ds:a0d2h (twelve words, -1 for
   none). `report` is the block from a0d0h. Returns the number listed. */
uint16_t w1b_list_report_heroes(uint8_t *report, const uint8_t *side, const uint8_t *count, const uint8_t *armies)
{
    W1HeroReport out;
    int16_t listed;

    memset(&out, 0, sizeof out);
    vector_world.armies = (W1Army *)(uintptr_t)armies;
    vector_world.high_water = (int16_t)w1b_word(count, 0, 0);
    vector_world.player = (int8_t)side[0];
    listed = (int16_t)w1_list_report_heroes(&vector_world, &out);
    w1b_put(report, 0, 0, (uint16_t)out.count);
    for (int i = 0; i < W1_REPORT_HEROES; ++i) {
        w1b_put(report, 0, (uint16_t)(2 + 2 * i), (uint16_t)out.slots[i]);
    }
    return (uint16_t)listed;
}

static W1SavedGame cycle_game;

/* 200c:1280. Moves the reviewed city (word ds:a076h) to the next (`reverse` 0) or previous city of the side (byte
   ds:7ea6h), wrapping round the 80 records at ds:4632h; it stays put without another. On a change the original
   redraws the city's vector targets (2f0e:11e4), selects the font word ds:25e0h (34b7:0370) and draws the name field
   at the city record's name (3587:020e). */
void w1b_cycle_vector_dialog_city(int16_t reverse, const uint8_t *side, uint8_t *current, const uint8_t *cities,
                                  const uint8_t *font)
{
    W1VectorReview panel;
    int16_t before = (int16_t)w1b_word(current, 0, 0);

    memset(&panel, 0, sizeof panel);
    memcpy(cycle_game.production.cities, cities, sizeof cycle_game.production.cities);
    cycle_game.production.player = (int8_t)side[0];
    cycle_game.production.high_water = 0;
    panel.active = 1;
    panel.city = before;
    w1_apply_review_control(&panel, &cycle_game, reverse ? W1_REVIEW_PREV : W1_REVIEW_NEXT);
    if (panel.city == before) {
        return;
    }
    w1b_put(current, 0, 0, (uint16_t)panel.city);
    W1C_CALL(w1c_draw_city_vector_targets_g7)((uint16_t)panel.city, 1);
    W1C_CALL(w1c_set_font_g2)(w1b_word(font, 0, 0));
    (void)W1C_CALL(w1c_draw_label_field_g2)(0x2c, 0x88, (uint16_t)(panel.city * 100 + 0x4636), 0x82);
}
