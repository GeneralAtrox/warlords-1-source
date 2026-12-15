#include <stdint.h>
#include <string.h>

#include "block_words.h"
#include "hero_report.h"
#include "hooks_group2.h"
#include "hooks_r10a.h"
#include "hooks_r5_g2.h"
#include "hooks_r5g1.h"
#include "hooks_r6_g2.h"
#include "hooks_r7_g7.h"
#include "savegame.h"
#include "warlords1.h"

/* Block-form wrappers (retail 2.10) over the live hero report: the report words at ds:a0cch (selected hero,
   item, hero count, then the twelve roster slots), the army records in segment 38f4h (24 bytes, W1Army), the 14
   item records at ds:217eh (W1ItemRecord), the object list (count ds:a86ah, ids ds:a97ah, name addresses
   ds:ae34h) and the 80 city records at ds:4632h (W1ProductionCity). The live code decides; the wrappers make the
   original's drawing calls from its results. */

W1C_CALLEE_HOOK(void, w1c_draw_hero_map_p3c5, (void))
W1C_CALLEE_HOOK(void, w1c_scroll_hero_items_p3c5, (int16_t step))

static W1SavedGame game_p3c5;
static W1PlayerRules rules_p3c5;
static W1PlayerOrders orders_p3c5;

static void load_report_p3c5(W1HeroReport *report, const uint8_t *block)
{
    memset(report, 0, sizeof *report);
    report->selected = (int16_t)w1b_word(block, 0xa0cc, 0xa0cc);
    report->item = (int16_t)w1b_word(block, 0xa0cc, 0xa0ce);
    report->count = (int16_t)w1b_word(block, 0xa0cc, 0xa0d0);
    for (int i = 0; i < W1_REPORT_HEROES; ++i)
        report->slots[i] = (int16_t)w1b_word(block, 0xa0cc, (uint16_t)(0xa0d2 + 2 * i));
}

static void load_world_p3c5(const uint8_t *armies, int16_t high_water, const uint8_t *side)
{
    memset(&orders_p3c5, 0, sizeof orders_p3c5);
    orders_p3c5.game = &game_p3c5;
    orders_p3c5.rules = &rules_p3c5;
    game_p3c5.production.armies = (W1Army *)(uintptr_t)armies;
    game_p3c5.production.high_water = high_water;
    game_p3c5.production.player = side ? (int8_t)side[0] : 0;
    game_p3c5.production.tiles = NULL;
}

static void marker_p3c5(void *context, const W1Army *unit, int kind)
{
    const uint8_t *cells = context;

    W1C_CALL(w1c_pin_blit8_g1)(0x3fc, (int16_t)w1b_word(cells, 0x247c, 0x247c),
                               (int16_t)w1b_word(cells, 0x247c, (uint16_t)(0x247e + 2 * kind)), 6, 3, 0x50a,
                               (int16_t)((uint16_t)unit->x * 2 + 2), (int16_t)((uint16_t)unit->y + 2));
}

/* 200c:1e64. The strategic picture, a marker for every listed hero and the selected one, then the minimap to
   408,5 through the blit callback ds:a6b0h. `cells` is ds:247ch (marker column, then the eight marker rows). */
void w1b_draw_hero_report_map(const uint8_t *report, const uint8_t *armies, const uint8_t *cells)
{
    W1HeroReport live;

    load_report_p3c5(&live, report);
    W1C_CALL(w1c_pin_blit8_g1)(0x32a, 0, 0, 0xe0, 0xa0, 0x50a, 0, 0);
    w1_walk_hero_report_markers(&live, (const W1Army *)(const void *)armies, marker_p3c5, (void *)cells);
    W1C_CALL(w1c_pin_blit8_g1)(0x50a, 0, 0, 0xe0, 0xa0, (uint16_t)0x880e, 0x198, 5);
}

/* 200c:2168. A click at (x, y) on the minimap picks the nearest listed hero (co-located heroes in turn); the
   original then describes it (200c:1a7a, pinned) with the pointer hidden. */
void w1b_pick_report_hero(int16_t x, int16_t y, uint8_t *report, const uint8_t *armies)
{
    W1HeroReport live;

    load_report_p3c5(&live, report);
    load_world_p3c5(armies, 8, NULL);
    if (!w1_pick_report_hero(&orders_p3c5, &live, x, y)) return;
    w1b_put(report, 0xa0cc, 0xa0cc, (uint16_t)live.selected);
    W1C_CALL(w1c_hide_pointer_r10a)();
    W1C_CALL(w1c_draw_report_hero_r10a)();
    W1C_CALL(w1c_restore_pointer_r10a)();
}

/* 200c:1fd2. `step` -1 redraws, 0 moves up and 1 down one item (unchecked: the buttons guard it); the three
   item lines, the Up and Down button states and the selected item's effect and value. `names` starts at ds:ae32h
   (the entry before the first), `fonts` at ds:25dah. */
void w1b_scroll_hero_items(int16_t step, uint8_t *report, const uint8_t *list_count, const uint8_t *ids,
                           const uint8_t *names, const uint8_t *items, const uint8_t *fonts)
{
    static W1Inventory inventory;
    W1HeroReport live;
    int up, down;
    uint16_t name;

    memset(&live, 0, sizeof live);
    live.item = (int16_t)w1b_word(report, 0xa0ce, 0xa0ce);
    inventory.list.count = (int16_t)w1b_word(list_count, 0, 0);
    if (step != -1) w1_step_hero_item(&live, step != 0);
    w1b_put(report, 0xa0ce, 0xa0ce, (uint16_t)live.item);
    W1C_CALL(w1c_set_font_r10a)(w1b_word(fonts, 0x25da, 0x25e6));
    up = w1_hero_item_scroll_enabled(&inventory, &live, 0);
    W1C_CALL(w1c_button_state_g2)(0x6b, up ? 1 : 2);
    name = up ? w1b_word(names, 0xae32, (uint16_t)(0xae32 + 2 * live.item)) : 0x3c94;
    (void)W1C_CALL(w1c_draw_label_field_g2)(0x50, 0x4d, name, 0xaf);
    down = w1_hero_item_scroll_enabled(&inventory, &live, 1);
    W1C_CALL(w1c_button_state_g2)(0x6c, down ? 1 : 2);
    name = down ? w1b_word(names, 0xae32, (uint16_t)(0xae36 + 2 * live.item)) : 0x3c96;
    (void)W1C_CALL(w1c_draw_label_field_g2)(0x50, 0x67, name, 0xaf);
    if (inventory.list.count == 0) {
        (void)W1C_CALL(w1c_draw_label_field_g2)(0x50, 0x5a, 0x3ca4, 0xaf);
        W1C_CALL(w1c_set_font_r10a)(w1b_word(fonts, 0x25da, 0x25da));
        (void)W1C_CALL(w1c_draw_label_field_g2)(0xe, 0x5a, 0x3ca6, 0x34);
        return;
    }
    (void)W1C_CALL(w1c_draw_label_field_g2)(0x50, 0x5a, w1b_word(names, 0xae32, (uint16_t)(0xae34 + 2 * live.item)),
                                            0xaf);
    W1C_CALL(w1c_set_font_r10a)(w1b_word(fonts, 0x25da, 0x25da));
    {
        uint16_t id = w1b_word(ids, 0xa97a, (uint16_t)(0xa97a + 2 * live.item));
        const W1ItemRecord *item = (const W1ItemRecord *)(const void *)(items + 30 * (int16_t)id);

        W1C_CALL(w1c_draw_text_r10a)(0xe, 0x5a, item->effect == 2 ? 0x3c98 : 0x3c9e);
        W1C_CALL(w1c_draw_number_field_g7)(0x3a, 0x5a, (uint16_t)(int16_t)item->value, 8);
    }
}

/* 200c:1a7a. Describes the selected hero: the live code builds its item list (written back to the object list
   globals as the original's 2e03:0000 leaves them), sums the effects, finds the nearest city, the companions on
   its tile (sorted) and whether it stands in a city; the original then draws the name, the city line, the four
   numbers, the report index, seven companion cells, the Next and Prev button states, the minimap (200c:1e64) and
   the item lines (200c:1fd2(-1)). `tiles` is the map at its segment offset 42h, `classes` ds:3934h. */
void w1b_describe_report_hero(uint8_t *report, const uint8_t *count, const uint8_t *side, const uint8_t *armies,
                              const uint8_t *items, uint8_t *list_count, uint8_t *ids, uint8_t *names,
                              const uint8_t *cities, const uint8_t *tiles, const uint8_t *classes,
                              const uint8_t *fonts)
{
    W1HeroReport live;
    const W1Army *hero;
    uint64_t cell = 0;
    int in_city;

    load_report_p3c5(&live, report);
    load_world_p3c5(armies, (int16_t)w1b_word(count, 0, 0), side);
    game_p3c5.production.tiles = (uint16_t *)(uintptr_t)tiles;
    memcpy(game_p3c5.production.cities, cities, sizeof game_p3c5.production.cities);
    memcpy(game_p3c5.inventory.items, items, sizeof game_p3c5.inventory.items);
    for (int i = 0; i < 128; ++i)
        rules_p3c5.terrain[i] = (int16_t)w1b_word(classes, 0x3934, (uint16_t)(0x3934 + 2 * i));
    in_city = w1_describe_report_hero(&orders_p3c5, &live);
    w1b_put(report, 0xa0cc, 0xa0ce, (uint16_t)live.item);
    for (int i = 0; i < game_p3c5.inventory.list.count; ++i) {
        const char *name = game_p3c5.inventory.list.names[i];

        w1b_put(ids, 0, (uint16_t)(2 * i), (uint16_t)game_p3c5.inventory.list.ids[i]);
        w1b_put(names, 0, (uint16_t)(2 * i), (uint16_t)(0x217e + (name - game_p3c5.inventory.items[0].name)));
    }
    w1b_put(list_count, 0, 0, (uint16_t)game_p3c5.inventory.list.count);

    hero = &game_p3c5.production.armies[live.slots[live.selected]];
    W1C_CALL(w1c_hide_pointer_g2)();
    W1C_CALL(w1c_set_font_g2)(w1b_word(fonts, 0x25da, 0x25e0));
    (void)W1C_CALL(w1c_draw_label_field_g2)(0x58, 6, (uint16_t)(hero->serial * 20 + 0xcc88), 0x99);
    (void)W1C_CALL(w1c_draw_label_field_g2)(0x58, 0x13, (uint16_t)(live.city * 100 + 0x4636), 0x82);
    W1C_CALL(w1c_draw_number_field_g7)(0xe9, 0x30, (uint16_t)hero->strength, 0x10);
    W1C_CALL(w1c_draw_number_field_g7)(0xe9, 0x3d, (uint16_t)hero->moves, 0x10);
    W1C_CALL(w1c_draw_number_field_g7)(0x62, 0x30, (uint16_t)live.strength_bonus, 0x10);
    W1C_CALL(w1c_draw_number_field_g7)(0x62, 0x3d, (uint16_t)live.command_bonus, 0x10);
    W1C_CALL(w1c_set_font_g2)(w1b_word(fonts, 0x25da, 0x25da));
    (void)W1C_CALL(w1c_draw_text_word_g7)(0x31, 0x13, in_city ? 0x3c8f : 0x3c8a);
    W1C_CALL(w1c_draw_number_field_g7)(0xc, 0x77, (uint16_t)(live.selected + 1), 8);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&cell, 0x230, 0x8c, 0x20, 0xe);
    for (int i = 6; i >= 0; --i) {
        W1C_CALL(w1c_copy_picture_to_window_g2)(0x528, &cell, (int16_t)(i * 0x23 + 0xc), 0x1e);
        if (live.companions[i] != -1)
            W1C_CALL(w1c_draw_report_army_icon_g7)(w1b_word(side, 0, 0),
                                                   (uint16_t)game_p3c5.production.armies[live.companions[i]].type,
                                                   (int16_t)(i * 0x23 + 0xc), 0x1e);
    }
    W1C_CALL(w1c_button_state_g2)(0x6e, live.slots[1] == -1 ? 2 : 1);
    W1C_CALL(w1c_button_state_g2)(0x6d, live.slots[1] == -1 ? 2 : 1);
    W1C_CALL(w1c_draw_hero_map_p3c5)();
    W1C_CALL(w1c_scroll_hero_items_p3c5)(-1);
    W1C_CALL(w1c_restore_pointer_g2)();
}
