#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_io.h"
#include "demo_diff_orders.h"
#include "block_words.h"
#include "hooks_r6_g3.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g5.h"
#include "hooks_r7_g9.h"
#include "player_orders.h"
#include "savegame.h"

/* Block-form wrappers (retail 2.10) over the live human movement orders. Army records live in segment 38f4h as
   emulated (24 bytes, W1Army). The selection is the leader far pointer ds:b2e2h, the eight slot far pointers
   ds:b2bah, group mode ds:377ch, group moves ds:b716h, group count ds:ad5eh and group costs ds:cfa8h; the map is
   the far tile array at offset 42h of the segment in ds:92f6h, terrain classes ds:3934h, unit costs ds:37b4h
   (twelve words per unit type); the view is x ds:af00h, y ds:af04h, left ds:b712h, right ds:b6f6h, top ds:ad60h
   and bottom ds:d1cah; the command panel mode is 38f4:bc14. */

uint16_t w1b_deselect_player_army(int16_t redraw_tile, int16_t erase_marker, int16_t redraw_panel, uint8_t *leader,
                                  uint8_t *panel_mode);

typedef struct {
    uint8_t *vx, *vy, *left, *right, *top, *bottom;
} W1bViewBlocks_p3c8;

typedef struct {
    int16_t first;
    uint8_t *leader, *panel;
    uint32_t start;
} W1bOrderShow_p3c8;

static void refresh_p3c8(void *display)
{
    (void)display;
    W1C_CALL(w1c_refresh_input_cursor_g3)();
}

/* 2b32:0918(0, 1, 1) is the proven deselect wrapper; the leader cell still holds the spent leader here. */
static void spend_p3c8(void *display)
{
    W1bOrderShow_p3c8 *show = display;
    (void)w1b_deselect_player_army(0, 1, 1, show->leader, show->panel);
}

static void redraw_p3c8(void *display)
{
    (void)display;
    (void)W1C_CALL(w1c_redraw_tactical_view_g5)();
}

static void status_p3c8(void *display)
{
    W1bOrderShow_p3c8 *show = display;
#ifdef W1C_DEMO_102
    w1_demo_order_status();
#else
    (void)W1C_CALL(w1c_selected_army_status_g3)(show->first);
#endif
    show->first = 0;
}

static uint32_t ticks_p3c8(void)
{
    uint8_t ticks[4] = {0};

    (void)W1C_CALL(w1c_bios_ticks_g5)(0, ticks);
    return (uint32_t)w1b_word(ticks, 0, 0) | (uint32_t)w1b_word(ticks, 0, 2) << 16;
}

/* The pacing 1cdf:0000 makes around each routed step (DOS timing, which the board does not do): the BIOS ticks
   before the step; after it, unless the elapsed clock (39e5:2ade) reads -1, it polls the ticks until they go
   back, gain three, or 10,001 polls have passed. Only the first step's status redraw gets 1. */
static void pace_p3c8(void *display, int done)
{
    W1bOrderShow_p3c8 *show = display;
    int32_t polls = 0;

    if (!done) {
        show->start = ticks_p3c8();
        return;
    }
    show->first = 0;
    if (W1C_CALL(w1c_elapsed_long_g9)() == UINT32_MAX)
        return;
    for (;;) {
        uint32_t now = ticks_p3c8(), gap = now - show->start;

        if ((int32_t)now < (int32_t)show->start || (int16_t)(gap >> 16) > 0 ||
            ((gap >> 16) == 0 && (uint16_t)gap >= 3) || polls > 10000)
            break;
        ++polls;
    }
}

static const W1OrderPresenter presenter_p3c8 = {refresh_p3c8, spend_p3c8, redraw_p3c8, status_p3c8, NULL};
/* The route planner runs the cursor refresh too, as original code the live planner has no place for, so a routed
   move leaves 352b:003a pinned and unlogged. */
static const W1OrderPresenter route_presenter_p3c8 = {NULL, spend_p3c8, redraw_p3c8, status_p3c8, pace_p3c8};

static W1Army *far_army_p3c8(const uint8_t *cell)
{
    uint16_t offset = w1b_word(cell, 0, 0), segment = w1b_word(cell, 0, 2);

    return offset || segment ? (W1Army *)w1_dos_pointer(segment, offset) : NULL;
}

static void load_view_p3c8(W1Viewport *view, const W1bViewBlocks_p3c8 *v)
{
    view->x = (int16_t)w1b_word(v->vx, 0, 0);
    view->y = (int16_t)w1b_word(v->vy, 0, 0);
    view->left = (int16_t)w1b_word(v->left, 0, 0);
    view->right = (int16_t)w1b_word(v->right, 0, 0);
    view->top = (int16_t)w1b_word(v->top, 0, 0);
    view->bottom = (int16_t)w1b_word(v->bottom, 0, 0);
}

static void store_view_p3c8(const W1Viewport *view, const W1bViewBlocks_p3c8 *v)
{
    w1b_put(v->vx, 0, 0, (uint16_t)view->x);
    w1b_put(v->vy, 0, 0, (uint16_t)view->y);
    w1b_put(v->left, 0, 0, (uint16_t)view->left);
    w1b_put(v->right, 0, 0, (uint16_t)view->right);
    w1b_put(v->top, 0, 0, (uint16_t)view->top);
    w1b_put(v->bottom, 0, 0, (uint16_t)view->bottom);
}

/* The live orders over the blocks; the selection and view are copies, the armies and the map are the blocks. */
static void load_orders_p3c8(W1PlayerOrders *orders, W1SavedGame *game, W1PlayerRules *rules, uint8_t *pool,
                             const uint8_t *count, const uint8_t *side, uint8_t *tiles, const uint8_t *classes,
                             const uint8_t *costs, const uint8_t *group_costs, const uint8_t *group_count,
                             const uint8_t *leader, const uint8_t *slots, const uint8_t *group,
                             const uint8_t *group_moves)
{
    memset(orders, 0, sizeof *orders);
    for (int i = 0; i < 128; ++i)
        rules->terrain[i] = (int16_t)w1b_word(classes, 0, (uint16_t)(2 * i));
    for (int i = 0; i < 16 * 12; ++i)
        rules->costs[i / 12][i % 12] = (int16_t)w1b_word(costs, 0, (uint16_t)(2 * i));
    for (int i = 0; i < 12; ++i)
        game->group_costs[i] = (int16_t)w1b_word(group_costs, 0, (uint16_t)(2 * i));
    game->production.armies = (W1Army *)(void *)pool;
    game->production.tiles = (uint16_t *)(void *)tiles;
    game->production.high_water = (int16_t)w1b_word(count, 0, 0);
    game->production.player = (int16_t)w1b_word(side, 0, 0);
    game->group_count = (int16_t)w1b_word(group_count, 0, 0);
    game->group_moves = (int16_t)w1b_word(group_moves, 0, 0);
    orders->edition = W1C_GAME_EDITION;
    orders->game = game;
    orders->rules = rules;
    orders->selection.leader = far_army_p3c8(leader);
    for (int i = 0; i < 8; ++i)
        orders->selection.slot[i] = far_army_p3c8(slots + 4 * i);
    orders->selection.group_active = (int16_t)w1b_word(group, 0, 0);
    orders->selection.group_moves = game->group_moves;
    orders->presenter = &presenter_p3c8;
}

/* 1cdf:02d2. One step of the selected army or stack in compass direction 0..7; `first` goes to the army status
   redraw (2d3c:0348). The original's cursor refresh (352b:003a), tactical redraw (1a12:0214) and status redraw
   are pinned and made through the live presenter; its find_army, mark_group_done, claim_nearby_towers and
   refresh_tile_occupancy run as original code, its deselect (2b32:0918) as original code with its drawing pinned. */
int16_t w1b_step_player_army(int16_t direction, int16_t first, uint8_t *pool, const uint8_t *count,
                             const uint8_t *side, uint8_t *tiles, const uint8_t *classes, const uint8_t *costs,
                             const uint8_t *group_costs, const uint8_t *group_count, uint8_t *leader,
                             const uint8_t *slots, const uint8_t *group, uint8_t *group_moves, uint8_t *vx,
                             uint8_t *vy, uint8_t *left, uint8_t *right, uint8_t *top, uint8_t *bottom,
                             uint8_t *panel)
{
    static W1SavedGame game;
    static W1PlayerRules rules;
    W1PlayerOrders orders;
    W1bViewBlocks_p3c8 view = {vx, vy, left, right, top, bottom};
    W1bOrderShow_p3c8 show;
    int16_t result;

    show.first = first;
    show.leader = leader;
    show.panel = panel;
    load_orders_p3c8(&orders, &game, &rules, pool, count, side, tiles, classes, costs, group_costs, group_count,
                     leader, slots, group, group_moves);
    orders.display = &show;
    load_view_p3c8(&game.view, &view);
    result = w1_step_player_army(&orders, direction);
    w1b_put(group_moves, 0, 0, (uint16_t)orders.selection.group_moves);
    store_view_p3c8(&game.view, &view);
    return result;
}

/* 1cdf:0000. Moves the selection along the route the planner (3257:08b7, run as original code against live
   w1_build_selected_route) builds to (x, y), one paced step at a time; the first step's status redraw gets 1. A
   blocked destination plays the feedback tone (1224:0004). The generator is the DS long at 8fa2h. */
int16_t w1b_move_player_to(int16_t x, int16_t y, uint8_t *rng, uint8_t *pool, const uint8_t *count,
                           const uint8_t *side, uint8_t *tiles, const uint8_t *classes, const uint8_t *costs,
                           const uint8_t *group_costs, const uint8_t *group_count, uint8_t *leader,
                           const uint8_t *slots, const uint8_t *group, uint8_t *group_moves, uint8_t *vx,
                           uint8_t *vy, uint8_t *left, uint8_t *right, uint8_t *top, uint8_t *bottom, uint8_t *panel)
{
    static W1SavedGame game;
    static W1PlayerRules rules;
    W1PlayerOrders orders;
    W1bViewBlocks_p3c8 view = {vx, vy, left, right, top, bottom};
    W1bOrderShow_p3c8 show;
    uint32_t state;
    int16_t result;

    memset(&show, 0, sizeof show);
    show.first = 1;
    show.leader = leader;
    show.panel = panel;
    load_orders_p3c8(&orders, &game, &rules, pool, count, side, tiles, classes, costs, group_costs, group_count,
                     leader, slots, group, group_moves);
    memcpy(&state, rng, sizeof state);
    orders.rng = &state;
    orders.display = &show;
    orders.presenter = &route_presenter_p3c8;
    load_view_p3c8(&game.view, &view);
    result = w1_move_player_to(&orders, x, y);
    if (orders.blocked_move_alert)
        W1C_CALL(w1c_play_feedback_tone_g1)();
    memcpy(rng, &state, sizeof state);
    w1b_put(group_moves, 0, 0, (uint16_t)orders.selection.group_moves);
    store_view_p3c8(&game.view, &view);
    return result;
}
