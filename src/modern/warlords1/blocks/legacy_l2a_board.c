#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "army_commands.h"
#include "block_io.h"
#include "city_orders.h"
#include "economy.h"
#include "hooks_r5_g2.h"
#include "hooks_r5g1.h"
#include "hooks_r6_g3.h"
#include "hooks_r7_g4.h"
#include "hooks_r7_g5.h"
#include "hooks_r7_g8.h"
#include "player_orders.h"
#include "warlords1.h"

/* Block-form wrappers (legacy list 2, retail 2.10) that put already-rebuilt modern functions through the shared
   checker. Each takes the original's DGROUP blocks, converts them to the modern structs, calls the modern
   function, writes the state back in the original byte layout and makes the same calls to the original
   redraw callees (original code on both sides, so their arguments and effects are compared). */

/* 1b90:0970: erase the selection marker (19d8:0038) and clear the selection phase word. */
W1C_CALLEE_HOOK(void, w1c_clear_attack_marker_l2a, (void))

static uint16_t word_of(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static void put_word_of(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

/* A far pointer cell (offset, segment): zero in both words is a null pointer. */
static void *far_of(const uint8_t *cell)
{
    uint16_t offset = word_of(cell), segment = word_of(cell + 2);

    if (offset == 0 && segment == 0) {
        return NULL;
    }
    return w1_dos_pointer(segment, offset);
}

/* 1a12:0a42. The side word ds:7ea6 picks the 20-byte player record at ds:20deh (capital x at +6, y at +8 of the
   modern record); the focus (af00h, af04h) and the viewport words (left b712h, top ad60h, right b6f6h, bottom
   d1cah) are written, then the tactical view is redrawn. */
uint16_t w1b_focus_player_capital(const uint8_t *side, const uint8_t *players, uint8_t *focus_x, uint8_t *focus_y,
                                  uint8_t *top, uint8_t *left, uint8_t *right, uint8_t *bottom)
{
    static W1SavedGame game;
    int16_t index = (int16_t)word_of(side);

    game.production.player = index;
    game.player_records[index].capital_x = (int16_t)word_of(players + index * 20 + 6);
    game.player_records[index].capital_y = (int16_t)word_of(players + index * 20 + 8);
    w1_focus_player_capital(&game);
    put_word_of(focus_x, (uint16_t)game.view.x);
    put_word_of(focus_y, (uint16_t)game.view.y);
    put_word_of(top, (uint16_t)game.view.top);
    put_word_of(left, (uint16_t)game.view.left);
    put_word_of(right, (uint16_t)game.view.right);
    put_word_of(bottom, (uint16_t)game.view.bottom);
    (void)W1C_CALL(w1c_redraw_tactical_view_g5)();
    return 1;
}

/* 1a12:0b9a. The leader is the far pointer at ds:b2e2; nothing happens without one. */
uint16_t w1b_center_selected_army(const uint8_t *leader, uint8_t *focus_x, uint8_t *focus_y)
{
    W1Viewport view;
    const W1Army *unit = (const W1Army *)far_of(leader);

    memset(&view, 0, sizeof view);
    if (!w1_center_selected_army(&view, unit)) {
        return 0;
    }
    put_word_of(focus_x, (uint16_t)view.x);
    put_word_of(focus_y, (uint16_t)view.y);
    (void)W1C_CALL(w1c_redraw_tactical_view_g5)();
    return 1;
}

/* 2cad:0832. `row` picks the item id from the list ids at ds:a97ah; the item records start at ds:217eh; the
   hero is the far pointer at ds:b2b6. */
void w1b_drop_listed_item(int16_t row, const uint8_t *ids, uint8_t *items, const uint8_t *hero_cell)
{
    const W1Army *hero = (const W1Army *)far_of(hero_cell);
    W1ItemRecord *item = (W1ItemRecord *)(items + (int16_t)word_of(ids + row * 2) * 30);

    w1_drop_listed_item(item, hero);
    W1C_CALL(w1c_redraw_visible_tile_g1)((uint16_t)item->x, (uint16_t)item->y);
    W1C_CALL(w1c_redraw_command_panel_g3)();
}

/* 2b32:0918. Leader far pointer ds:b2e2, redraw flags as arguments. The original leaves the cell alone and
   returns 1 without a selection. */
uint16_t w1b_deselect_player_army(int16_t redraw_tile, int16_t erase_marker, int16_t redraw_panel, uint8_t *leader,
                                  uint8_t *panel_mode)
{
    static W1SavedGame game;
    W1PlayerOrders orders;
    int16_t x, y;

    memset(&orders, 0, sizeof orders);
    orders.game = &game;
    orders.selection.leader = (W1Army *)far_of(leader);
    if (!orders.selection.leader) {
        return 1;
    }
    x = orders.selection.leader->x;
    y = orders.selection.leader->y;
    game.selected_army_offset = word_of(leader);
    w1_deselect_player_army(&orders);
    put_word_of(leader, game.selected_army_offset);
    if (!orders.selection.leader) put_word_of(leader + 2, 0);
    if (erase_marker) {
        W1C_CALL(w1c_clear_attack_marker_l2a)();
    }
    if (redraw_tile) {
        W1C_CALL(w1c_redraw_visible_tile_g1)((uint16_t)x, (uint16_t)y);
    }
    if (redraw_panel) {
        put_word_of(panel_mode, 999);
        W1C_CALL(w1c_redraw_command_panel_g3)();
    }
    W1C_CALL(w1c_attack_cursor_direction_g3)();
    return 1;
}

/* 2b32:08a8. Leader far pointer ds:b2e2, the eight stack pointers at ds:b2ba, group mode ds:377c, the side
   upkeep words at ds:20be. The original always clears the three words; the modern routine returns early when
   nothing is selected (never so in play), so the specs seed a leader. */
void w1b_disband_selected_armies(uint8_t *leader, const uint8_t *slots, uint8_t *group, uint8_t *upkeep)
{
    static W1SavedGame game;
    W1PlayerOrders orders;
    int i;

    memset(&orders, 0, sizeof orders);
    orders.game = &game;
    orders.selection.leader = (W1Army *)far_of(leader);
    for (i = 0; i < 8; ++i) {
        orders.selection.slot[i] = (W1Army *)far_of(slots + 4 * i);
    }
    orders.selection.group_active = (int16_t)word_of(group);
    /* An owner byte above 7 would index past the table; the original then writes the words that follow
       it (ds:20ceh on), which the struct's next 8 words stand for. */
    for (i = 0; i < 16; ++i) {
        ((int16_t *)(void *)game.production.upkeep)[i] = (int16_t)word_of(upkeep + 2 * i);
    }
    game.selected_army_offset = word_of(leader);
    w1_disband_selected_armies(&orders);
    for (i = 0; i < 16; ++i) {
        put_word_of(upkeep + 2 * i, (uint16_t)((int16_t *)(void *)game.production.upkeep)[i]);
    }
    put_word_of(leader, game.selected_army_offset);
    if (!orders.selection.leader) put_word_of(leader + 2, 0);
    put_word_of(group, (uint16_t)orders.selection.group_active);
    W1C_CALL(w1c_clear_attack_marker_l2a)();
    (void)W1C_CALL(w1c_redraw_tactical_view_g5)();
    W1C_CALL(w1c_redraw_command_panel_g3)();
}

/* 2f0e:03b6. The reviewed city is the near pointer at ds:737e into the 100-byte city records at ds:4632h. */
void w1b_stop_city_order(uint8_t *current, uint8_t *cities, uint8_t *panel_mode)
{
    static W1Production world;
    W1CityOrders orders;
    int16_t city = (int16_t)((word_of(current) - W1C_ADDR(0x4632u, 0x3a90u)) / 100u);

    memset(&orders, 0, sizeof orders);
    memcpy(&world.cities[city], cities + city * 100, 100);
    orders.mode = W1_REVIEW_CITY;
    orders.city = city;
    w1_stop_city_order(&orders, &world);
    memcpy(cities + city * 100, &world.cities[city], 100);
    put_word_of(current, orders.mode == W1_CITY_CLOSED ? 0 : word_of(current));
    put_word_of(panel_mode, 999);
    W1C_CALL(w1c_prepare_review_g8)(1, 0);
    W1C_CALL(w1c_redraw_command_panel_g3)();
}

/* 2f0e:03f8. The reviewed-city pointer at ds:737e is cleared. */
void w1b_close_city_orders(uint8_t *current, uint8_t *panel_mode)
{
    W1CityOrders orders;

    memset(&orders, 0, sizeof orders);
    orders.mode = W1_REVIEW_CITY;
    orders.city = (int16_t)((word_of(current) - W1C_ADDR(0x4632u, 0x3a90u)) / 100u);
    w1_close_city_orders(&orders);
    put_word_of(current, orders.mode == W1_CITY_CLOSED ? 0 : word_of(current));
    put_word_of(panel_mode, 999);
    W1C_CALL(w1c_redraw_command_panel_g3)();
    W1C_CALL(w1c_prepare_review_g8)(1, 0);
}

static void redraw_map_report(void *context, enum W1ReportAction action, int16_t city, int16_t flag,
                              const char *message)
{
    (void)context;
    (void)city;
    (void)flag;
    (void)message;
    if (action == W1_REDRAW_MAP) {
        W1C_CALL(w1c_prepare_review_g8)(0, 0);
    }
}

/* 2f0e:0fe6. The reporting city index is the word at ds:a352; its vector flag lives in the city record. */
void w1b_cancel_city_vector(const uint8_t *selected, uint8_t *cities)
{
    static W1Production world;
    W1ProductionReport report;
    int16_t city = (int16_t)word_of(selected);

    memset(&report, 0, sizeof report);
    memcpy(&world.cities[city], cities + city * 100, 100);
    report.selected_city = city;
    report.display = redraw_map_report;
    w1_cancel_city_vector(&world, &report);
    memcpy(cities + city * 100, &world.cities[city], 100);
}

static void exhausted_notice(void *context)
{
    (void)context;
    W1C_CALL(w1c_draw_war_notice_g4)(W1C_ADDR(0x6c4c, 0x60b6));
}

/* 2e41:0186. Army pool (24-byte records, count at ds:acc8), the 100-byte city records at ds:4632h, the side word
   ds:7ea6, the diplomacy table's human flags at ds:7e86, upkeep ds:20be, income ds:20ce and the player records
   at ds:20de (gold at +2). */
uint16_t w1b_settle_turn_treasury(uint8_t *pool, const uint8_t *count, const uint8_t *cities, const uint8_t *side,
                                  const uint8_t *human, uint8_t *upkeep, uint8_t *income, uint8_t *players)
{
    static W1SavedGame game;
    int16_t index = (int16_t)word_of(side);
    int i;

    game.production.armies = (W1Army *)pool;
    game.production.high_water = (int16_t)word_of(count);
    game.production.player = index;
    memcpy(game.production.cities, cities, sizeof game.production.cities);
    for (i = 0; i < 8; ++i) {
        game.diplomacy.human[i] = (int16_t)word_of(human + 2 * i);
        game.player_records[i].gold = (int16_t)word_of(players + 20 * i + 2);
    }
    w1_settle_turn_treasury(&game, exhausted_notice, NULL);
    put_word_of(upkeep + 2 * index, (uint16_t)game.production.upkeep[index]);
    put_word_of(income + 2 * index, (uint16_t)game.income[index]);
    put_word_of(players + 20 * index + 2, (uint16_t)game.player_records[index].gold);
    return 1;
}
