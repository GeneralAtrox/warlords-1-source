#include <stdint.h>
#include "block_edition.h"
#include "demo_diff_orders.h"
#include <string.h>

#include "army.h"
#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_l2h.h"
#include "city_orders.h"
#include "hooks_r10a.h"
#include "hooks_r10c.h"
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

#define ARMY_SEGMENT_P3C8 W1C_ARMY_SEG

W1C_CALLEE_HOOK(int16_t, w1c_sprintf2_p3c8,
                (uint8_t *unused_buffer, uint16_t format, uint16_t first, uint16_t second))
W1C_CALLEE_HOOK(void, w1c_finish_order_p3c8, (void))
W1C_CALLEE_HOOK(int16_t, w1c_load_picture_p3c8, (int16_t id))
W1C_CALLEE_HOOK(void, w1c_release_p3c8, (uint8_t *unused_picture))
W1C_CALLEE_HOOK(void, w1c_font_p3c8, (uint16_t font))
W1C_CALLEE_HOOK(void, w1c_label_p3c8, (int16_t x, int16_t y, uint8_t *unused_text))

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
    W1C_CALL(w1c_blit_g2)(W1C_ARMIES, (uint16_t)sx, (uint16_t)sy, (uint16_t)width, (uint16_t)height, W1C_TACTICAL, (uint16_t)x,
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
    W1C_CALL(w1c_draw_strategic_map_g8)((uint16_t)(W1C_ADDR(0x4632, 0x3a90) + 100 * city), (uint16_t)kind);
}

void w1b_draw_city_vector_targets(int16_t city, int16_t copy, const uint8_t *cities, uint8_t *current,
                                  const uint8_t *side)
{
    W1Production *world = &world_p3c8;
    int index;

    if (!copy)
        W1C_CALL(w1c_prepare_review_r10a)(0, 0);
    else
        W1C_CALL(w1c_blit_g2)(W1C_STRATEGIC, 0, 0, 0xe0, 0xa0, W1C_TACTICAL, 0, 0);
    if (city != -1) w1b_put(current, 0, 0, (uint16_t)(W1C_ADDR(0x4632, 0x3a90) + 100 * city));
    memcpy(world->cities, cities, sizeof world->cities);
    world->player = (int16_t)w1b_word(side, 0, 0);
    index = (int16_t)(w1b_word(current, 0, 0) - W1C_ADDR(0x4632, 0x3a90)) / 100;
    w1_draw_city_vector_targets_with(world, index, vector_marker_p3c8, 0);
#ifndef W1C_DEMO_102
    W1C_CALL(w1c_hide_pointer_r10a)();
#endif
    if (!copy)
        W1C_CALL(w1c_finish_review_g8)();
    else
        W1C_CALL(w1c_blit_g2)(W1C_TACTICAL, 0, 0, 0xe0, 0xa0, W1C_SCREEN, 0x198, 5);
#ifndef W1C_DEMO_102
    W1C_CALL(w1c_restore_pointer_r10a)();
#endif
}

/* 2f0e:0002. The click on a destination city while a unit is ordered with a vector: the tile of the click names the
   city (class 56h..79h; the corner of a four-tile city by the class modulo 4), which must be the side's own, with
   a unit slot chosen (word ds:7eh); the current city is the record ds:737eh points at. A destination equal to the
   current city, one with four routes already ending there, or a price above the gold shows a notice picture and
   sounds the tone once (flag ds:b8b8h); otherwise the live order is placed and its text is shown. The unit types are
   the ones the current city can build, in order. Tiles: map words behind the segment word ds:9390h. */
static void order_notice_p3c8(uint16_t x, uint16_t y, uint8_t *tone)
{
    uint64_t rectangle = 0;

    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, x, y, 0x22, 0x10);
    W1C_CALL(w1c_copy_picture_to_window_g2)(W1C_TERRAIN, &rectangle, 0x173, 0xa8);
    if (w1b_word(tone, 0, 0) == 0) W1C_CALL(w1c_tone_r10a)();
    w1b_put(tone, 0, 0, 1);
}

void w1b_send_selected_city_unit(int16_t x, int16_t y, uint8_t *cities, uint8_t *tiles, const uint8_t *side,
                                 uint8_t *players, const uint8_t *enhance, uint8_t *current, const uint8_t *slot,
                                 uint8_t *tone, uint8_t *review)
{
    W1CityOrders orders;
    W1Production *world = &game_p3c8.production;
    int who = (int)(w1b_word(side, 0, 0) & 7);
    uint16_t gold_at = (uint16_t)(20 * who);
    int16_t chosen = (int16_t)w1b_word(slot, 0, 0);
    int16_t origin = (int16_t)((int16_t)(w1b_word(current, 0, 0) - W1C_ADDR(0x4632, 0x3a90)) / 100);
    int16_t destination;
    enum W1CityOrderResult result;
    uint8_t text[96];

    memcpy(world->cities, cities, sizeof world->cities);
    world->tiles = (uint16_t *)(void *)(tiles + 0x42);
    world->player = (int16_t)w1b_word(side, 0, 0);
    game_p3c8.player_records[who].gold = (int16_t)w1b_word(players, 0, gold_at);
    game_p3c8.enhance[who] = (int16_t)w1b_word(enhance, 0, (uint16_t)(2 * who));
    memset(&orders, 0, sizeof orders);
    orders.mode = chosen == -1 ? W1_CITY_CLOSED : W1_PICK_VECTOR;
    orders.city = origin;
    orders.slot = chosen;
    for (int type = 0; type < W1_CITY_UNIT_TYPES && orders.count < W1_CITY_MENU_SLOTS; ++type)
        if (world->cities[origin].available[type]) orders.types[orders.count++] = (int16_t)type;
    result = w1_send_selected_city_unit(&orders, W1C_GAME_EDITION, &game_p3c8, x, y);
    if (result == W1_CITY_NO_CHANGE) return;
#ifdef W1C_DEMO_102
    /* 1fb6:88ce rejects slot five before displaying any notice. */
    if (result == W1_CITY_INVALID_VECTOR) {
        W1C_CALL(w1c_tone_r10a)();
        return;
    }
#endif
    if (result == W1_CITY_SAME_DESTINATION) {
        order_notice_p3c8(600, 0xb5, tone);
    } else if (result == W1_CITY_VECTOR_LIMIT) {
        order_notice_p3c8(600, 0xa5, tone);
    } else if (result == W1_CITY_TOO_EXPENSIVE) {
        order_notice_p3c8(0x230, 0xa0, tone);
    } else {
        destination = w1_owned_city_on_tile(world, x, y);
        memcpy(cities, world->cities, sizeof world->cities);
        w1b_put(players, 0, gold_at, (uint16_t)game_p3c8.player_records[who].gold);
        (void)W1C_CALL(w1c_sprintf2_p3c8)(text, W1C_ADDR(0x6c9b, 0x6105), (uint16_t)(W1C_ADDR(0x4632, 0x3a90) + 100 * origin + 4),
                                          (uint16_t)(W1C_ADDR(0x4632, 0x3a90) + 100 * destination + 4));
        W1C_CALL(w1c_notice_r10c)(text);
        w1b_put(current, 0, 0, 0);
        w1b_put(review, 0, 0, 999);
        W1C_CALL(w1c_prepare_review_r10a)(1, 0);
        W1C_CALL(w1c_redraw_panel_r10a)();
        W1C_CALL(w1c_finish_order_p3c8)();
    }
}

/* 2f0e:0ad8. One city's production turn for the human side: a city of another side, or one not producing, returns 0
   at once; more than one turn left counts one down (and one turn up) and returns 0; otherwise the review is prepared
   (16c7:0150(0, 0)), the live function builds the unit and its text in the caller's buffer (the second argument,
   100 bytes) and the display steps go through the original callees in the original order: 16c7:0150 redraws,
   2e41:032c(city record, flag) marks a city, 16c7:01ec shows the map, 1312:2016(text) shows a message. The text
   pieces are the original's DGROUP strings: the formats at ds:744eh, 7487h and 74afh (a leading "%s" is the city
   name, the rest is the live message), the suffixes " - Produced!" (747ah, 74d2h) and " -> " (74aah), the unit
   names behind the word table ds:44f2h. The 2b32:0008 army search leaves its group table at ds:af36h, which the
   wrapper rewrites from the live search. ds:a352h is the review city the original clears a full city's vector for. */
static void report_display_p3c8(void *context, enum W1ReportAction action, int16_t city, int16_t flag,
                                const char *message)
{
    (void)context;
    if (action == W1_REDRAW_MAP)
        W1C_CALL(w1c_prepare_review_r10a)(0, 0);
    else if (action == W1_MARK_CITY)
        W1C_CALL(w1c_draw_strategic_map_g8)((uint16_t)(W1C_ADDR(0x4632, 0x3a90) + 100 * city), (uint16_t)flag);
    else if (action == W1_SHOW_MAP)
        W1C_CALL(w1c_finish_review_g8)();
    else
        W1C_CALL(w1c_notice_r10c)((uint8_t *)(void *)message);
}

static void store_group_p3c8(uint8_t *group, const W1Production *world)
{
    for (int i = 0; i < 8; ++i) {
        const W1Army *found = world->found_group[i];
        uint16_t at = (uint16_t)(4 * i);

        w1b_put(group, 0, at, found ? (uint16_t)((found - world->armies) * 24) : 0);
        w1b_put(group, 0, (uint16_t)(at + 2), found ? ARMY_SEGMENT_P3C8 : 0);
    }
}

int16_t w1b_report_city_production(int16_t index, uint8_t *text, uint8_t *cities, uint8_t *serials, uint8_t *upkeep,
                                   const uint8_t *ports, uint8_t *tiles, uint8_t *armies, uint8_t *high_water,
                                   const uint8_t *side, uint8_t *group, const uint8_t *selected,
                                   const uint8_t *names, const uint8_t *strings)
{
    W1Production *world = &world_p3c8;
    W1ProductionReport report;
    int16_t result;

    load_world_p3c8(cities, serials, upkeep, ports, tiles, armies, high_water, side);
    for (int i = 0; i < 8; ++i) world->found_group[i] = NULL;
    memset(&report, 0, sizeof report);
    for (int i = 0; i < 16; ++i)
        report.units[i] = (const char *)names + ((int)w1b_word(names, W1C_ADDR(0x4440, 0x38d8), (uint16_t)(W1C_ADDR(0x44f2, 0x398a) + 2 * i)) - W1C_ADDR(0x4440, 0x38d8));
    report.port_blocked = (const char *)strings + (W1C_ADDR(0x744e, 0x68ca) + 2 - W1C_ADDR(0x7440, 0x68bc));
    report.port_full = (const char *)strings + (W1C_ADDR(0x7487, 0x6903) + 2 - W1C_ADDR(0x7440, 0x68bc));
    report.city_full = (const char *)strings + (W1C_ADDR(0x74af, 0x692b) + 2 - W1C_ADDR(0x7440, 0x68bc));
    report.produced = (const char *)strings + (W1C_ADDR(0x747a, 0x68f6) - W1C_ADDR(0x7440, 0x68bc));
    report.to_city = (const char *)strings + (W1C_ADDR(0x74aa, 0x6926) - W1C_ADDR(0x7440, 0x68bc));
    report.selected_city = (int16_t)w1b_word(selected, 0, 0);
    report.display = report_display_p3c8;
    result = w1_report_city_production(W1C_GAME_EDITION, world, &report, index, (char *)text, 100);
    memcpy(cities, world->cities, sizeof world->cities);
    memcpy(serials, world->serials, sizeof world->serials);
    memcpy(upkeep, world->upkeep, sizeof world->upkeep);
    w1b_put(high_water, 0, 0, (uint16_t)world->high_water);
    store_group_p3c8(group, world);
    return result;
}

/* 2f0e:07d2. The unit description of the send-to-city order: the dialog picture 11a6:067c(1) loaded into the record
   at ds:2eeh, when it loads, has the unit's rectangle blitted to the screen picture 880eh through the pointer
   ds:a6b0h and is released (3845:094e); then the font ds:25e6h is set and the four labels are drawn at x a0h, y 8h,
   18h, 28h and 38h: the unit's name (the pointer table ds:44f2h), the current city's name and its move and
   strength with the formats ds:73c0h and 73c9h. The unit slot is the word ds:7eh, its type the word table ds:0b6b2h,
   the current city the record ds:737eh points at. */
typedef struct {
    uint16_t font;
} UnitDetails_p3c8;

static void unit_art_p3c8(void *context, const uint16_t *r)
{
    (void)context;
#ifdef W1C_DEMO_102
    w1_demo_unit_art(r);
#else
    uint8_t picture[32] = { 0 };
    if (!W1C_CALL(w1c_load_picture_p3c8)(1)) return;
    W1C_CALL(w1c_blit_g2)(0x2ee, r[0], r[1], r[2], r[3], W1C_SCREEN, r[4], r[5]);
    W1C_CALL(w1c_release_p3c8)(picture);
#endif
}

static void unit_text_p3c8(void *context, unsigned row, const char *label)
{
    const UnitDetails_p3c8 *details = context;

    if (row == 0) W1C_CALL(w1c_font_p3c8)(details->font);
    W1C_CALL(w1c_label_p3c8)(0xa0, (int16_t)(8 + 16 * row), (uint8_t *)(uintptr_t)label);
}

void w1b_draw_city_unit_details(const uint8_t *cities, const uint8_t *current, const uint8_t *slot,
                                const uint8_t *types, const uint8_t *names, const uint8_t *font)
{
    static const W1UnitDetailsPainter painter = { unit_art_p3c8, unit_text_p3c8 };
    UnitDetails_p3c8 details;
    int type = (int16_t)w1b_word(types, 0xb6b2, (uint16_t)(0xb6b2 + 2 * (int16_t)w1b_word(slot, 0, 0)));
    const W1ProductionCity *city =
        (const W1ProductionCity *)(const void *)(cities + (w1b_word(current, 0, 0) - W1C_ADDR(0x4632, 0x3a90)));
    const char *name = (const char *)names + ((int)w1b_word(names, W1C_ADDR(0x4440, 0x38d8), (uint16_t)(W1C_ADDR(0x44f2, 0x398a) + 2 * type)) - W1C_ADDR(0x4440, 0x38d8));

    details.font = w1b_word(font, 0, 0);
    w1_draw_city_unit_details_with(&painter, &details, city, (unsigned)type, name);
}
