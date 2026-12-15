#include <stdint.h>
#include <string.h>

#include "army_pick.h"
#include "block_io.h"
#include "block_words.h"
#include "hooks_r10a.h"
#include "hooks_r10c.h"
#include "hooks_r10d.h"
#include "hooks_r10e.h"
#include "hooks_r5_g2.h"
#include "hooks_r5g1.h"
#include "hooks_r6_g2.h"
#include "hooks_r6_g3.h"
#include "hooks_r7_g7.h"
#include "inventory.h"
#include "player_orders.h"
#include "stack_report.h"
#include "warlords1.h"

/* Block-form wrappers (lane 4B, retail 2.10) over the live board pointer and selection orders. The viewport
   words are left ds:b712h and top ad60h; the map is the segment the original addresses as 409dh (and through the
   segment word ds:93a2h), tile words from offset 42h, 109 words a row; terrain classes are the words at ds:3934h;
   the active side is the word ds:7ea6h; the selected army is the far pointer ds:b2e2h (offset, segment). */

static W1Army *far_army_p3c6(const uint8_t *cell)
{
    uint16_t offset = w1b_word(cell, 0, 0), segment = w1b_word(cell, 0, 2);

    return offset == 0 && segment == 0 ? NULL : (W1Army *)w1_dos_pointer(segment, offset);
}

/* 31e1:0042. The board pointer's cursor: 17f0:0632 reads the pointer; on the board the tool state of button 2
   (1312:1ab4) picks city orders (any state but 1) or army orders, where the BIOS shift bits at 0:417h give the
   plain cursor. The live pointer cursor (0..13) goes to 31e1:04e0 with its panel action word: 999 for none and
   for the side strip, 0 for a move sector, 6 the strategic map, 3 select, 5 plain, 1 attack, 7 a city. An attack
   also stores the live attack sector plus one in the first word of the segment held at ds:93a4h. */
int16_t w1b_attack_cursor_direction(const uint8_t *left, const uint8_t *top, const uint8_t *map,
                                    const uint8_t *terrain, const uint8_t *side, const uint8_t *leader,
                                    const uint8_t *shift_flags, uint8_t *sector)
{
    static const int16_t actions[14] = {999, 0, 0, 0, 0, 0, 0, 0, 0, 6, 3, 5, 1, 7};
    static W1SavedGame game;
    static W1PlayerRules rules;
    W1PlayerOrders orders;
    int16_t px = 0, py = 0, x, y;
    int cursor, i;

    W1C_CALL(w1c_read_pointer_r10e)(&px, &py);
    memset(&orders, 0, sizeof orders);
    orders.edition = W1_RETAIL_210;
    orders.game = &game;
    orders.rules = &rules;
    orders.selection.leader = far_army_p3c6(leader);
    game.view.left = (int16_t)w1b_word(left, 0, 0);
    game.view.top = (int16_t)w1b_word(top, 0, 0);
    game.production.tiles = (uint16_t *)(void *)(map + 0x42);
    game.production.player = (int16_t)w1b_word(side, 0, 0);
    for (i = 0; i < 128; ++i) {
        rules.terrain[i] = (int16_t)w1b_word(terrain, 0, (uint16_t)(2 * i));
    }
    if (px > 8 && px < 367 && py > 5 && py < 164 && W1C_CALL(w1c_tool_state_r10d)(2) != 1) {
        cursor = w1_city_order_pointer_tile(&orders, px, py, &x, &y);
    } else {
        cursor = w1_player_pointer_tile(&orders, px, py, shift_flags[0] & 3, &x, &y);
    }
    W1C_CALL(w1c_set_cursor_r10c)((int16_t)cursor, cursor == 10 && px >= 367 ? 999 : actions[cursor]);
    if (cursor == 12) {
        w1b_put(sector, 0, 0, (uint16_t)(attack_cursor_direction(&orders, px, py) + 1));
    }
    return 1;
}

/* Block-form wrappers (lane 4B, retail 2.10) over the live army picker and the stack report's selection. The
   army pool is the block at offset 0 of the segment in ds:9370h (24-byte records, W1Army's layout), `water` its
   count ds:acc8h, `side` the active side ds:7ea6h, `priorities` the signed bytes at ds:32eah, `costs` the 16 by 12
   travel costs at ds:37b4h. `selection` is the block from ds:b2b6h: the hero far pointer, the eight selected far
   pointers at +4 and the leader at +2Ch (b2e2h); `mode` is the group word ds:377ch and the group travel results
   are the count ds:ad5eh, the moves ds:b716h and the 12 costs at ds:cfa8h. */

W1C_CALLEE(int16_t, w1c_pointer_state_17f0_0006_r9f, (void));
W1C_CALLEE(void, w1c_pointer_position_31e1_0004_r9f, (int16_t *unused_x, int16_t *unused_y));
W1C_CALLEE(uint16_t, w1c_read_bios_ticks_g2, (int16_t mode, uint8_t *ticks));
/* 1312:1a0c: the variant word of a board button (the picture of a stack report row). */
W1C_CALLEE_HOOK(int16_t, w1c_button_variant_p3c6, (int16_t id))

typedef struct {
    uint8_t *pool, *selection, *mode, *count, *moves, *group_costs;
    uint16_t segment;
} P3c6Selection;

static W1SavedGame game_p3c6;
static W1PlayerRules rules_p3c6;

static void put_army_p3c6(const P3c6Selection *s, uint8_t *cell, const W1Army *army)
{
    w1b_put(cell, 0, 0, army ? (uint16_t)((const uint8_t *)army - s->pool) : 0);
    w1b_put(cell, 0, 2, army ? s->segment : 0);
}

static void open_orders_p3c6(W1PlayerOrders *o, const P3c6Selection *s, const uint8_t *water, const uint8_t *side,
                             const int8_t *priorities, const uint8_t *costs)
{
    int i;

    memset(o, 0, sizeof *o);
    o->edition = W1_RETAIL_210;
    o->game = &game_p3c6;
    o->rules = &rules_p3c6;
    if (priorities) {
        memcpy(rules_p3c6.priorities, priorities, sizeof rules_p3c6.priorities);
        memcpy(rules_p3c6.costs, costs, sizeof rules_p3c6.costs);
    }
    game_p3c6.production.armies = (W1Army *)(void *)s->pool;
    if (water) {
        game_p3c6.production.high_water = (int16_t)w1b_word(water, 0, 0);
        game_p3c6.production.player = (int16_t)(int8_t)side[0];
    }
    if (s->count) {
        game_p3c6.group_count = (int16_t)w1b_word(s->count, 0, 0);
        game_p3c6.group_moves = (int16_t)w1b_word(s->moves, 0, 0);
        for (i = 0; i < 12; ++i) {
            game_p3c6.group_costs[i] = (int16_t)w1b_word(s->group_costs, 0, (uint16_t)(2 * i));
        }
    }
    o->hero = far_army_p3c6(s->selection);
    for (i = 0; i < 8; ++i) {
        o->selection.slot[i] = far_army_p3c6(s->selection + 4 + 4 * i);
    }
    o->selection.leader = far_army_p3c6(s->selection + 0x2c);
    o->selection.group_active = (int16_t)w1b_word(s->mode, 0, 0);
}

static void store_orders_p3c6(const W1PlayerOrders *o, const P3c6Selection *s)
{
    int i;

    put_army_p3c6(s, s->selection, o->hero);
    for (i = 0; i < 8; ++i) {
        put_army_p3c6(s, s->selection + 4 + 4 * i, o->selection.slot[i]);
    }
    put_army_p3c6(s, s->selection + 0x2c, o->selection.leader);
    w1b_put(s->mode, 0, 0, (uint16_t)o->selection.group_active);
    if (!s->count) {
        return;
    }
    w1b_put(s->count, 0, 0, (uint16_t)game_p3c6.group_count);
    w1b_put(s->moves, 0, 0, (uint16_t)game_p3c6.group_moves);
    for (i = 0; i < 12; ++i) {
        w1b_put(s->group_costs, 0, (uint16_t)(2 * i), (uint16_t)game_p3c6.group_costs[i]);
    }
}

/* 2b32:036a. The tile is the pointer's (17f0:0006 says a pointer is present; 31e1:0004 gives its hotspot pixel,
   mapped through the viewport words ds:b712h and ds:ad60h) or the focus words ds:af00h/af04h. Unless the whole
   stack is asked for, the BIOS clock (39e5:2ef2) times a repeated pick against the previous tick and tile
   (ds:4512h, ds:4516h) and the speed class ds:208ah; BIOS shift bit 8 (Alt, 39e5:2ede) also asks for the stack.
   The live picker runs; on success the panel action word (es:bc14h of the pool segment) becomes 0, the command
   panel and the leader's tile are redrawn, its army or group marker drawn and the cursor updated. The previous
   tick is stored only when `previous_ticks` is given (with the whole stack the original stores an uninitialised
   local there). */
int16_t w1b_pick_player_army(int16_t whole_stack, uint8_t *pool, const uint8_t *pool_segment, const uint8_t *water,
                             const uint8_t *side, const uint8_t *priorities, const uint8_t *costs, uint8_t *selection,
                             uint8_t *mode, uint8_t *count, uint8_t *moves, uint8_t *group_costs, const uint8_t *left,
                             const uint8_t *top, const uint8_t *focus, const uint8_t *speed, uint8_t *previous_ticks,
                             uint8_t *previous_tile, uint8_t *action)
{
    P3c6Selection s = {pool, selection, mode, count, moves, group_costs, 0};
    W1PlayerOrders orders;
    W1PickTiming timing;
    uint8_t ticks[4] = {0, 0, 0, 0};
    int16_t px = 0, py = 0, x, y, picked;

    s.segment = w1b_word(pool_segment, 0, 0);
    memset(&timing, 0, sizeof timing);
    if (W1C_CALL(w1c_pointer_state_17f0_0006_r9f)() != 0) {
        W1C_CALL(w1c_pointer_position_31e1_0004_r9f)(&px, &py);
        x = (int16_t)((int16_t)w1b_word(left, 0, 0) + (px - 8) / 40);
        y = (int16_t)((int16_t)w1b_word(top, 0, 0) + (py - 5) / 20);
    } else {
        x = (int16_t)w1b_word(focus, 0, 0);
        y = (int16_t)w1b_word(focus, 0, 4);
    }
    if (!whole_stack) {
        (void)W1C_CALL(w1c_read_bios_ticks_g2)(0, ticks);
        timing.ticks = (uint32_t)w1b_word(ticks, 0, 0) | (uint32_t)w1b_word(ticks, 0, 2) << 16;
    }
    timing.alt_down = (int16_t)((W1C_CALL(w1c_bios_key_g3)(2) & 8) != 0);
    if (previous_ticks) {
        timing.previous_ticks = (uint32_t)w1b_word(previous_ticks, 0, 0) | (uint32_t)w1b_word(previous_ticks, 0, 2) << 16;
    }
    timing.previous_x = (int16_t)w1b_word(previous_tile, 0, 0);
    timing.previous_y = (int16_t)w1b_word(previous_tile, 0, 2);
    timing.speed_class = (int16_t)w1b_word(speed, 0, 0);
    open_orders_p3c6(&orders, &s, water, side, (const int8_t *)(const void *)priorities, costs);
    picked = w1_pick_player_army(&orders, &timing, x, y, 0, whole_stack);
    w1b_put(previous_tile, 0, 0, (uint16_t)timing.previous_x);
    w1b_put(previous_tile, 0, 2, (uint16_t)timing.previous_y);
    if (previous_ticks) {
        w1b_put(previous_ticks, 0, 0, (uint16_t)timing.previous_ticks);
        w1b_put(previous_ticks, 0, 2, (uint16_t)(timing.previous_ticks >> 16));
    }
    store_orders_p3c6(&orders, &s);
    if (!picked) {
        return 0;
    }
    w1b_put(action, 0, 0, 0);
    W1C_CALL(w1c_redraw_command_panel_g3)();
    x = orders.selection.leader->x;
    y = orders.selection.leader->y;
    W1C_CALL(w1c_redraw_visible_tile_g1)((uint16_t)x, (uint16_t)y);
    if (orders.selection.group_active) {
        W1C_CALL(w1c_draw_selected_group_marker_g3)((uint16_t)x, (uint16_t)y);
    } else {
        W1C_CALL(w1c_draw_selected_army_marker_g3)((uint16_t)x, (uint16_t)y);
    }
    W1C_CALL(w1c_attack_cursor_direction_g3)();
    return 1;
}

/* 2b32:0f76. The report's eight row slots are the words at ds:a85ah (-1 for none); a row counts as checked when its
   board button 3Bh + row (1312:1a0c, asked for rows 7..0 that hold a slot) shows picture 14. The live selection
   then replaces the leader and the eight far pointers, the group travel and the selection marks. */
void w1b_apply_stack_report(const uint8_t *rows, uint8_t *pool, const uint8_t *pool_segment,
                            const uint8_t *priorities, const uint8_t *costs, uint8_t *selection, uint8_t *mode,
                            uint8_t *count, uint8_t *moves, uint8_t *group_costs)
{
    P3c6Selection s = {pool, selection, mode, count, moves, group_costs, 0};
    W1PlayerOrders orders;
    W1StackReport report;
    int row;

    s.segment = w1b_word(pool_segment, 0, 0);
    memset(&report, 0, sizeof report);
    report.count = 8;
    for (row = 7; row >= 0; --row) {
        report.slots[row] = (int16_t)w1b_word(rows, 0, (uint16_t)(2 * row));
        if (report.slots[row] != -1 && W1C_CALL(w1c_button_variant_p3c6)((int16_t)(row + 0x3b)) == 14) {
            report.checked |= (uint8_t)(1u << row);
        }
    }
    open_orders_p3c6(&orders, &s, NULL, NULL, (const int8_t *)(const void *)priorities, costs);
    w1_apply_stack_report(&orders, &report);
    store_orders_p3c6(&orders, &s);
}

/* 3435:0020: store x, y, width and height as a rectangle. */
W1C_CALLEE_HOOK(uint16_t, w1c_set_rect_p3c6, (uint8_t *unused_rect, int16_t x, int16_t y, int16_t width,
                                              int16_t height))

/* The carried-item list (count ds:a86ah, ids ds:a97ah, name addresses ds:ae34h) as the original's globals; an item
   name is the address of its 30-byte record at ds:217eh. A list never rebuilt (count -1) is left alone. */
static void store_item_list_p3c6(const W1Inventory *items, uint8_t *count, uint8_t *ids, uint8_t *names)
{
    int i;

    if (items->list.count < 0) {
        return;
    }
    w1b_put(count, 0, 0, (uint16_t)items->list.count);
    for (i = 0; i < items->list.count; ++i) {
        w1b_put(ids, 0, (uint16_t)(2 * i), (uint16_t)items->list.ids[i]);
        w1b_put(names, 0, (uint16_t)(2 * i),
                (uint16_t)(0x217eu + (uint16_t)((const char *)items->list.names[i] - (const char *)items->items)));
    }
}

/* 2b32:09c2. The Stack report's rows: every row button (3Bh + row) gets picture 16 and its slot word at ds:a85ah
   becomes -1; the live report fills the slots (side ds:7ea6h, leader b2e2h, heroes' item bonus from the items at
   ds:217eh and the hero table at offset 16h of the segment in ds:9376h) and the selected rows (the leader, or every
   member in group mode, in the original's order) get picture 14. The header and each row are drawn: a hero's name
   (20-byte rows at ds:cch88 by serial; one longer than 15 takes the picture's place) or the type name (word table
   ds:44f2h), the army picture, the kind (word table ds:44e8h), a hero's bonus, the moves and the strength, in the
   fonts at ds:25d8h and ds:25dah. Returns the row count, as the original leaves it in AX. */
int16_t w1b_open_stack_report(uint8_t *rows, uint8_t *pool, const uint8_t *pool_segment, const uint8_t *water,
                              const uint8_t *side, uint8_t *selection, uint8_t *mode, const uint8_t *items,
                              const uint8_t *heroes, uint8_t *list_count, uint8_t *list_ids, uint8_t *list_names,
                              const uint8_t *names, const uint8_t *fonts,
                              const uint8_t *type_names, const uint8_t *kind_names)
{
    P3c6Selection s = {pool, selection, mode, NULL, NULL, NULL, 0};
    W1PlayerOrders orders;
    W1StackReport report;
    uint8_t rect[8];
    int i, row;

    s.segment = w1b_word(pool_segment, 0, 0);
    for (row = 7; row >= 0; --row) {
        W1C_CALL(w1c_button_variant_g2)((int16_t)(row + 0x3b), 0x10);
        w1b_put(rows, 0, (uint16_t)(2 * row), 0xffff);
    }
    open_orders_p3c6(&orders, &s, water, side, NULL, NULL);
    memcpy(game_p3c6.inventory.items, items, sizeof game_p3c6.inventory.items);
    game_p3c6.inventory.list.count = -1;
    for (i = 0; i < 10; ++i) {
        rules_p3c6.hero_bonus[i] = (int16_t)w1b_word(heroes, 0, (uint16_t)(0x16 + 2 * i));
    }
    (void)w1_open_stack_report(&orders, &report);
    for (row = 0; row < report.count; ++row) {
        w1b_put(rows, 0, (uint16_t)(2 * row), (uint16_t)report.slots[row]);
    }
    for (i = 0; i < (orders.selection.group_active ? 8 : 1); ++i) {
        const W1Army *member = orders.selection.group_active ? orders.selection.slot[i] : orders.selection.leader;

        for (row = 0; row < report.count; ++row) {
            if ((report.checked >> row & 1) && member == &game_p3c6.production.armies[report.slots[row]]) {
                W1C_CALL(w1c_button_variant_g2)((int16_t)(row + 0x3b), 14);
            }
        }
    }
    W1C_CALL(w1c_button_state_g2)(0x3a, 1);
    W1C_CALL(w1c_set_font_g2)(w1b_word(fonts, 0, 2));
    W1C_CALL(w1c_draw_text_r10a)(0x70, 6, 0x456d);
    W1C_CALL(w1c_draw_text_r10a)(0xca, 6, 0x4572);
    for (row = 0; row < report.count; ++row) {
        const W1Army *army = &game_p3c6.production.armies[report.slots[row]];
        int16_t top = (int16_t)(15 * row + 0xe), line = (int16_t)(15 * row + 0x12);
        uint16_t name = (uint16_t)(0xcc88u + 0x14u * (uint16_t)army->serial);
        int long_name = 0;

        W1C_CALL(w1c_button_state_g2)((int16_t)(row + 0x3b), 1);
        W1C_CALL(w1c_set_font_g2)(w1b_word(fonts, 0, 2));
        if (army->type == 15) {
            long_name = strlen((const char *)names + (uint16_t)(name - 0xcc88u)) > 15;
            (void)W1C_CALL(w1c_draw_label_field_g2)(long_name ? 0x30 : 0x50, line, name, long_name ? 0x99 : 0x7a);
        } else {
            (void)W1C_CALL(w1c_draw_label_field_g2)(0x50, line, w1b_word(type_names, 0, (uint16_t)(2 * army->type)),
                                                    0x7a);
        }
        if (!long_name) {
            (void)W1C_CALL(w1c_set_rect_p3c6)(rect, (int16_t)(army->type * 32), (int16_t)(w1b_word(side, 0, 0) * 14),
                                              0x20, 0xe);
            W1C_CALL(w1c_draw_masked_sprite_g2)(0x3fc, (uint64_t *)(void *)rect, 0x28, top, 0x41a,
                                                w1b_word(rect, 0, 0), w1b_word(rect, 0, 2));
        }
        W1C_CALL(w1c_set_font_g2)(w1b_word(fonts, 0, 0));
        (void)W1C_CALL(w1c_draw_text_r10a)(0xd2, line, w1b_word(kind_names, 0, (uint16_t)(2 * report.kind[row])));
        if (army->type == 15) {
            W1C_CALL(w1c_draw_number_field_g7)(0xda, line, (uint16_t)report.bonus[row], 0x12);
        }
        W1C_CALL(w1c_set_font_g2)(w1b_word(fonts, 0, 2));
        W1C_CALL(w1c_draw_number_field_g7)(0x102, line, (uint16_t)(int16_t)army->moves, 0x12);
        W1C_CALL(w1c_draw_number_field_g7)(0x12a, line, (uint16_t)report.strength[row], 0x12);
    }
    store_item_list_p3c6(&game_p3c6.inventory, list_count, list_ids, list_names);
    return report.count;
}
