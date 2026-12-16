#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_words.h"
#include "hooks_r7_g9.h"
#include "legacy_p3c_b3.h"
#include "site_orders.h"

/* Block-form wrappers (lane 4B, retail 2.10) over the live AI march (3257:0004) and order (3257:04c6). The
   selection is the leader far pointer ds:b2e2 and the eight slots ds:b2ba into the armies at 38f4:0 (high water
   ds:acc8), the group flag ds:377c, group moves ds:b716 and the selected count ds:ad5e; the map is at 309d:0. */

W1C_CALLEE_HOOK(void, w1c_center_army_p3c3, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_ticks_p3c3, (int16_t mode, uint8_t *unused_ticks))
W1C_CALLEE_HOOK(int16_t, w1c_nearest_city_p3c3, (int16_t x, int16_t y))
W1C_CALLEE_HOOK(int16_t, w1c_reconsider_assault_p3c3, (void))
W1C_CALLEE_HOOK(void, w1c_attack_army_p3c3, (int16_t x, int16_t y))
W1C_CALLEE_HOOK(void, w1c_attack_neutral_p3c3, (int16_t x, int16_t y))
W1C_CALLEE_HOOK(void, w1c_search_site_p3c3, (void))

enum { ARMY_SEGMENT_P3C3 = W1C_ARMY_SEG };

typedef struct {
    const uint8_t *lead, *slots, *group, *selected, *show, *water, *group_costs, *types, *classes, *avoid, *player;
    uint8_t *moves, *next, *found, *armies, *tiles, *costs, *dice;
} MoveIoP3c3;

typedef struct {
    W1Selection stack;
    W1AIMovement move;
    int16_t class_words[128], cost_words[12];
} MarchP3c3;

typedef struct {
    const MoveIoP3c3 *io;
    const W1Selection *stack;
    int show;
    uint32_t start;
} MoveP3c3;

static const W1Army unsearched_p3c3 = {0};

static W1Army *army_at_p3c3(uint8_t *armies, const uint8_t *cell)
{
    uint16_t offset = w1b_word(cell, 0, 0), segment = w1b_word(cell, 0, 2);

    return segment == ARMY_SEGMENT_P3C3 ? (W1Army *)(void *)(armies + offset) : NULL;
}

/* The selection and march state from the globals; the stack search ds:af36 starts as a sentinel. */
static void begin_march_p3c3(MarchP3c3 *march, const MoveIoP3c3 *io)
{
    int i;

    memset(march, 0, sizeof *march);
    march->stack.leader = army_at_p3c3(io->armies, io->lead);
    for (i = 0; i < 8; ++i)
        march->stack.slot[i] = army_at_p3c3(io->armies, io->slots + 4 * i);
    march->stack.group_active = (int16_t)w1b_word(io->group, 0, 0);
    march->stack.group_moves = (int16_t)w1b_word(io->moves, 0, 0);
    load_words_p3c3(march->class_words, io->classes, 128);
    load_words_p3c3(march->cost_words, io->group_costs, 12);
    march->move.selection = &march->stack;
    march->move.armies = (W1Army *)(void *)io->armies;
    march->move.tiles = (uint16_t *)(void *)io->tiles;
    march->move.terrain_classes = march->class_words;
    march->move.group_costs = march->cost_words;
    march->move.army_count = (int16_t)w1b_word(io->water, 0, 0);
    march->move.player = (int16_t)w1b_word(io->player, 0, 0);
    march->move.selected_count = (int16_t)w1b_word(io->selected, 0, 0);
    for (i = 0; i < 8; ++i)
        march->move.found[i] = &unsearched_p3c3;
}

/* Group moves back to ds:b716, the step's tile to ds:a426/a428 and, when the march searched a stack, the eight
   far pointers of the search to ds:af36. */
static void end_march_p3c3(const MarchP3c3 *march, const MoveIoP3c3 *io)
{
    int i;

    w1b_put(io->moves, 0, 0, (uint16_t)march->stack.group_moves);
    if (march->stack.leader) {
        w1b_put(io->next, 0, 0, (uint16_t)march->move.next_x);
        w1b_put(io->next, 0, 2, (uint16_t)march->move.next_y);
    }
    if (march->move.found[0] == &unsearched_p3c3)
        return;
    for (i = 0; i < 8; ++i) {
        const W1Army *army = march->move.found[i];
        uint16_t at = army ? (uint16_t)((const uint8_t *)army - io->armies) : 0;

        w1b_put(io->found, 0, (uint16_t)(4 * i), at);
        w1b_put(io->found, 0, (uint16_t)(4 * i + 2), army ? ARMY_SEGMENT_P3C3 : 0);
    }
}

static uint32_t ticks_p3c3(void)
{
    uint8_t ticks[4] = {0};

    (void)W1C_CALL(w1c_ticks_p3c3)(0, ticks);
    return (uint32_t)w1b_word(ticks, 0, 0) | (uint32_t)w1b_word(ticks, 0, 2) << 16;
}

/* 3257:0004's route: the original calls 3257:08b7 (water flag 0), then reads the BIOS ticks before each step. */
static void build_move_route_p3c3(void *context, int16_t x, int16_t y, int16_t route[W1_ROUTE_WORDS])
{
    MoveP3c3 *move = context;
    const MoveIoP3c3 *io = move->io;
    uint8_t words[2 * W1_ROUTE_WORDS];

    pick_costs_p3c3(io->costs, io->group, io->group_costs, io->types, (uint16_t)(int16_t)move->stack->leader->type);
    (void)route_p3c3(move->stack->leader, 0, 0, x, y, 0, words, io->tiles, io->costs, io->classes, io->avoid,
                     io->player, io->dice);
    load_words_p3c3(route, words, W1_ROUTE_WORDS);
    if (route[0] != W1_ROUTE_END)
        move->start = ticks_p3c3();
}

/* After each step the original centres the view (1a12:0b9a) when ds:d1c2 is set, stops when no moves are left,
   then paces the march: with a clock (39e5:2ade not -1) it polls the BIOS ticks until three have passed since the
   step began (or they run backwards, or 10001 polls), and reads the ticks again for the next step. */
static void show_move_p3c3(void *context)
{
    MoveP3c3 *move = context;
    uint32_t now;
    int32_t polls = 0;

    if (move->show)
        W1C_CALL(w1c_center_army_p3c3)();
    if (!move->stack->group_moves)
        return;
    if (W1C_CALL(w1c_elapsed_long_g9)() != 0xffffffffu) {
        for (;;) {
            now = ticks_p3c3();
            if ((int32_t)now < (int32_t)move->start || (int32_t)(now - move->start) >= 3 || polls > 10000)
                break;
            ++polls;
        }
    }
    move->start = ticks_p3c3();
}

/* 3257:0004. The live AI step-by-step march of the selection towards (tx, ty). */
uint16_t w1b_move_ai_towards(int16_t tx, int16_t ty, const uint8_t *lead, const uint8_t *slots, const uint8_t *group,
                             uint8_t *moves, const uint8_t *selected, const uint8_t *show, uint8_t *next,
                             uint8_t *found, const uint8_t *water, uint8_t *armies, uint8_t *tiles, uint8_t *costs,
                             const uint8_t *group_costs, const uint8_t *types, const uint8_t *classes,
                             const uint8_t *avoid, const uint8_t *player, uint8_t *dice)
{
    const MoveIoP3c3 io = {lead, slots, group, selected, show, water, group_costs, types, classes, avoid, player,
                           moves, next, found, armies, tiles, costs, dice};
    MarchP3c3 march;
    MoveP3c3 context;
    int16_t result;

    begin_march_p3c3(&march, &io);
    memset(&context, 0, sizeof context);
    context.io = &io;
    context.stack = &march.stack;
    context.show = w1b_word(show, 0, 0) != 0;
    result = w1_move_ai_towards(&march.move, tx, ty, build_move_route_p3c3, show_move_p3c3, &context);
    end_march_p3c3(&march, &io);
    return (uint16_t)result;
}

/* The order's callees as the original's: nearest target city 29b2:0500, assault rethink 29b2:1566, attack
   2289:119e, neutral city attack 2491:0341, site search 1d88:1803, and the view centring 1a12:0b9a. */
static int16_t nearest_city_p3c3(void *context, int16_t x, int16_t y)
{
    (void)context;
    return W1C_CALL(w1c_nearest_city_p3c3)(x, y);
}

static void attack_army_p3c3(void *context, int16_t x, int16_t y)
{
    (void)context;
    W1C_CALL(w1c_attack_army_p3c3)(x, y);
}

static void attack_neutral_p3c3(void *context, int16_t x, int16_t y)
{
    (void)context;
    W1C_CALL(w1c_attack_neutral_p3c3)(x, y);
}

static int16_t reconsider_assault_p3c3(void *context)
{
    (void)context;
    return W1C_CALL(w1c_reconsider_assault_p3c3)();
}

static void search_site_p3c3(void *context)
{
    (void)context;
    W1C_CALL(w1c_search_site_p3c3)();
}

static void center_order_p3c3(void *context)
{
    (void)context;
    W1C_CALL(w1c_center_army_p3c3)();
}

/* 3257:04c6. The live w1_execute_observed_ai_order for the leader's destination (+14h: city 0..79 at ds:4632,
   site 100..139 at ds:7ec6, item 200..213 at ds:217e) with the original's callees. The march (3257:0004) runs
   with the avoid flag in ds:8416, which goes back to 0; it builds the route with the leader's cost row behind
   ds:93ac. The view is shown (centred) only when ds:d1c2 is set. Its march pacing (39e5:2ade, 39e5:2ef2) is not
   part of the live order: the spec pins the clock off. */
uint16_t w1b_execute_observed_ai_order(int16_t avoid_arg, const uint8_t *lead, const uint8_t *slots,
                                       const uint8_t *group, uint8_t *moves, const uint8_t *selected,
                                       const uint8_t *show, uint8_t *next, uint8_t *found, const uint8_t *water,
                                       uint8_t *armies, uint8_t *tiles, uint8_t *costs, const uint8_t *group_costs,
                                       const uint8_t *types, const uint8_t *classes, uint8_t *avoid,
                                       const uint8_t *player, uint8_t *dice, const uint8_t *cities,
                                       const uint8_t *sites, const uint8_t *items)
{
    static W1SavedGame game;
    static const W1AIOrderCallees callees = {NULL, nearest_city_p3c3, attack_army_p3c3, attack_neutral_p3c3,
                                             reconsider_assault_p3c3, search_site_p3c3};
    const MoveIoP3c3 io = {lead, slots, group, selected, show, water, group_costs, types, classes, avoid, player,
                           moves, next, found, armies, tiles, costs, dice};
    MarchP3c3 march;
    RouteMapP3c3 path;
    W1BattleState war;
    W1SiteSearch search;
    uint8_t row[32];
    int16_t result;

    begin_march_p3c3(&march, &io);
    march.move.next_x = INT16_MIN; /* the march sets it from the leader */
    memset(&game, 0, sizeof game);
    memcpy(game.production.cities, cities, sizeof game.production.cities);
    memcpy(game.inventory.sites, sites, sizeof game.inventory.sites);
    memcpy(game.inventory.items, items, sizeof game.inventory.items);
    memset(row, 0, sizeof row);
    if (march.stack.leader)
        pick_costs_p3c3(row, group, group_costs, types, (uint16_t)(int16_t)march.stack.leader->type);
    load_map_p3c3(&path, tiles, row, classes, dice, (int16_t)w1b_word(player, 0, 0), avoid_arg, 0);
    memset(&war, 0, sizeof war);
    war.edition = W1C_GAME_EDITION;
    war.game = &game;
    war.selection = &march.stack;
    memset(&search, 0, sizeof search);
    result = w1_execute_ai_order_with(&war, &march.move, &path.map, NULL, NULL, &search, &path.rng,
                                      w1b_word(show, 0, 0) ? center_order_p3c3 : NULL, NULL, &callees);
    if (march.move.next_x != INT16_MIN) {
        memcpy(costs, row, 24);
        w1b_put(avoid, 0, 0, 0);
        store_dice_p3c3(dice, path.rng);
        end_march_p3c3(&march, &io);
    }
    return (uint16_t)result;
}
