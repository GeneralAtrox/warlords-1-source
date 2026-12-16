#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "army_cycle.h"
#include "block_words.h"
#include "hooks_r10a.h"
#include "hooks_r6_g3.h"
#include "savegame.h"

/* Block-form wrapper (retail 2.10) over the live army cycle's group selection. Army records live in segment
   38f4h as emulated (24 bytes, W1Army); the selection globals from ds:b2b6h are the hero far pointer, the eight
   slot far pointers (b2bah) and, at b2e2h, the leader far pointer. */

W1C_CALLEE_HOOK(void, w1c_group_travel_p3c6, (void))
W1C_CALLEE(void, w1c_board_action_1a12_0b9a_r9f, (void));

static void put_far_p3c6(uint8_t *selection, uint16_t address, const W1Army *unit, const W1Army *pool)
{
    uint16_t offset = unit ? (uint16_t)((unit - pool) * (int)sizeof(W1Army)) : 0;

    w1b_put(selection, W1C_ADDR(0xb2b6, 0xa546), address, offset);
    w1b_put(selection, W1C_ADDR(0xb2b6, 0xa546), (uint16_t)(address + 2), unit ? W1C_ARMY_SEG : 0);
}

/* 1c8b:02c0. Selects the whole stack on the tile of the army at (offset, segment): live w1_select_cycle_group
   (selection, visited flags, leader by display priority ds:32eah, group travel, marks, centring). The original's
   travel (1cdf:07b2), marker clear, centring (1a12:0b9a), panel redraw and marker draw are pinned and made here
   in its order; its mark_player_selection (1c8b:049c) runs as original code. */
uint16_t w1b_select_cycle_group(uint16_t offset, uint16_t segment, uint8_t *armies, const uint8_t *count,
                                const uint8_t *side, const uint8_t *priorities, uint8_t *selection, uint8_t *group,
                                uint8_t *action)
{
    static W1SavedGame game;
    static W1PlayerRules rules;
    W1PlayerOrders orders;
    W1Army *pool = (W1Army *)(void *)armies;
    const W1Selection *chosen = &orders.selection;
    int result;

    (void)segment;
    memset(&orders, 0, sizeof orders);
    orders.game = &game;
    orders.rules = &rules;
    memcpy(rules.priorities, priorities, sizeof rules.priorities);
    game.production.armies = pool;
    game.production.high_water = (int16_t)w1b_word(count, 0, 0);
    game.production.player = (int8_t)side[0];
    result = w1_select_cycle_group(&orders, &pool[offset / sizeof(W1Army)]);
    for (int i = 0; i < 8; ++i)
        put_far_p3c6(selection, (uint16_t)(W1C_ADDR(0xb2ba, 0xa54a) + 4 * i), chosen->slot[i], pool);
    put_far_p3c6(selection, W1C_ADDR(0xb2e2, 0xa56a), chosen->leader, pool);
    put_far_p3c6(selection, W1C_ADDR(0xb2b6, 0xa546), orders.hero, pool);
    w1b_put(group, 0, 0, (uint16_t)chosen->group_active);
    W1C_CALL(w1c_group_travel_p3c6)();
    W1C_CALL(w1c_clear_marker_r10a)();
    W1C_CALL(w1c_board_action_1a12_0b9a_r9f)();
    w1b_put(action, 0, 0, 4);
    W1C_CALL(w1c_redraw_panel_r10a)();
    if (chosen->group_active)
        W1C_CALL(w1c_draw_selected_group_marker_g3)((uint16_t)chosen->leader->x, (uint16_t)chosen->leader->y);
    else
        W1C_CALL(w1c_draw_selected_army_marker_g3)((uint16_t)chosen->leader->x, (uint16_t)chosen->leader->y);
    return (uint16_t)result;
}
