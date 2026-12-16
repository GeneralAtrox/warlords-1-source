#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_io.h"
#include "pathfinding.h"
#include "player_search.h"

/* Block-form wrappers (legacy list 2j, retail 2.10) over already-rebuilt modern route and search functions.
   The original keeps the route search in DOS globals; the wrappers read them and put the results back. */

static uint16_t word_of(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static void put_word_of(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static W1Army *far_of(const uint8_t *cell)
{
    uint16_t offset = word_of(cell), segment = word_of(cell + 2);

    if (offset == 0 && segment == 0) {
        return NULL;
    }
    return (W1Army *)w1_dos_pointer(segment, offset);
}

/* 307e:153b. Takes `cost` from the movement of the hero (flag set, far pointer ds:b2b6), else of the whole group
   (ds:377c set: the group movement word ds:b716 and the eight far pointers at ds:b2ba) or the leader (ds:b2e2). */
uint16_t w1b_spend_search_movement(int16_t hero_flag, int16_t cost, const uint8_t *leader, const uint8_t *hero_slots,
                                   const uint8_t *group, uint8_t *group_moves)
{
    W1Selection selection;
    W1Army *hero = hero_flag ? far_of(hero_slots) : NULL;
    int i;

    memset(&selection, 0, sizeof selection);
    selection.leader = far_of(leader);
    for (i = 0; i < 8; ++i) {
        selection.slot[i] = far_of(hero_slots + 4 + 4 * i);
    }
    selection.group_active = (int16_t)word_of(group);
    selection.group_moves = (int16_t)word_of(group_moves);
    w1_spend_search_movement(&selection, hero, cost);
    put_word_of(group_moves, (uint16_t)selection.group_moves);
    return 1;
}

static void load_words(int16_t *out, const uint8_t *bytes, int count)
{
    int i;

    for (i = 0; i < count; ++i) {
        out[i] = (int16_t)word_of(bytes + 2 * i);
    }
}

static void store_words(uint8_t *bytes, const int16_t *in, int count)
{
    int i;

    for (i = 0; i < count; ++i) {
        put_word_of(bytes + 2 * i, (uint16_t)in[i]);
    }
}

/* 3257:0ce0. Cancels back-and-forth and merges adjacent steps in the 50-word route whose near pointer is ds:a358. */
uint16_t w1b_shorten_route(const uint8_t *route_cell, uint8_t *route)
{
    int16_t words[W1_ROUTE_WORDS];

    (void)route_cell;
    load_words(words, route, W1_ROUTE_WORDS);
    w1_shorten_route(W1C_GAME_EDITION, words);
    store_words(route, words, W1_ROUTE_WORDS);
    return 1;
}

/* 3257:0e49. The trial route (ds:a3c0, cost ds:a4c4) replaces the best (the 50 words behind the pointer ds:a358,
   cost ds:a4be) when cheaper; the result says whether it is good enough to stop (twice the distance ds:a4c2). */
uint16_t w1b_keep_cheaper_route(int16_t waypoint, const uint8_t *route_cell, const uint8_t *trial,
                                const uint8_t *trial_cost, uint8_t *best_cost, const uint8_t *distance, uint8_t *best)
{
    int16_t best_words[W1_ROUTE_WORDS], trial_words[W1_ROUTE_WORDS];
    uint16_t cost = word_of(best_cost);
    int16_t accepted;

    (void)route_cell;
    load_words(best_words, best, W1_ROUTE_WORDS);
    load_words(trial_words, trial, W1_ROUTE_WORDS);
    accepted = w1_route_keep_cheaper(best_words, &cost, trial_words, word_of(trial_cost), word_of(distance), waypoint);
    store_words(best, best_words, W1_ROUTE_WORDS);
    put_word_of(best_cost, cost);
    return (uint16_t)accepted;
}

/* Tile IDs 126 and 127 give class -1 in the retail table. ES:[class * 2]
   wraps to ES:fffe. Keep that word inside the array used by the live search. */
static const int16_t *route_costs(int16_t words[17], const uint8_t *segment)
{
    words[0] = (int16_t)word_of(segment + 0xfffe);
    load_words(words + 1, segment, 16);
    return words + 1;
}

/* 3257:0ee5. Ranks the 37 fixed waypoints by detour for the route whose start and target words are behind the
   pointer ds:a43c: the eight best go to ds:a42a (255 when there are fewer) and their far flags to ds:a4ac. */
uint16_t w1b_rank_route_waypoints(const uint8_t *points_cell, const uint8_t *points, const uint8_t *tiles,
                                  const uint8_t *costs, const uint8_t *classes, uint8_t *selected, uint8_t *distant)
{
    int16_t class_words[128], cost_words[17], rank[8], far_flag[8];
    W1PathMap map;
    int i;

    (void)points_cell;
    load_words(class_words, classes, 128);
    memset(&map, 0, sizeof map);
    map.edition = W1C_GAME_EDITION;
    map.tiles = (const uint16_t *)(const void *)(tiles + 0x42);
    map.terrain_classes = class_words;
    map.movement_costs = route_costs(cost_words, costs);
    w1_route_rank_waypoints(&map, (int16_t)word_of(points), (int16_t)word_of(points + 2),
                            (int16_t)word_of(points + 4), (int16_t)word_of(points + 6), rank, far_flag);
    for (i = 0; i < 8; ++i) {
#ifdef W1C_DEMO_102
        /* 1fb6:c99f indexes the compressed table. The live search skips
           Retail waypoint 28 but keeps the remaining Retail indices. */
        if (rank[i] > 28) --rank[i];
#endif
        put_word_of(selected + 2 * i, rank[i] < 0 ? 0xffu : (uint16_t)rank[i]);
        put_word_of(distant + 2 * i, (uint16_t)far_flag[i]);
    }
    return 1;
}

/* 3257:12ad. Traces one route leg from (sx, sy) to (tx, ty). Globals: the leg's step count and route words (ds:a35a,
   then 50 words), cost a4bc, search flags a43a (cheapest), a43e (allowance), a442 (reverse), a4c2 (distance),
   a4c6 (city target); ds:a43c points to the search's start and target words and the water flag, ds:a358 to the best
   route. The search's temporaries (a354, a440, a4a8, a4c0, a4ca, a4cc, the neighbour terrain table ds:b6c2) are
   scratch in the C: nothing else reads them. */
uint16_t w1b_trace_route_leg(int16_t sx, int16_t sy, int16_t tx, int16_t ty, uint8_t *steps_route, uint8_t *cost_cell,
                             const uint8_t *cheapest, const uint8_t *allowance, const uint8_t *reverse,
                             const uint8_t *distance, const uint8_t *city, const uint8_t *best, const uint8_t *pts,
                             const uint8_t *tiles, const uint8_t *costs, const uint8_t *classes, const uint8_t *avoid,
                             const uint8_t *player, uint8_t *dice)
{
    int16_t class_words[128], cost_words[17], route[W1_ROUTE_WORDS], steps;
    uint16_t cost;
    W1PathMap map;
    int16_t result;

    load_words(class_words, classes, 128);
    memset(&map, 0, sizeof map);
    map.edition = W1C_GAME_EDITION;
    map.tiles = (const uint16_t *)(const void *)(tiles + 0x42);
    map.terrain_classes = class_words;
    map.movement_costs = route_costs(cost_words, costs);
    map.rng = (uint32_t *)(void *)dice;
    map.player = (int16_t)word_of(player);
    map.avoid_stacks = (int16_t)word_of(avoid);
    map.allow_water_destination = (int16_t)word_of(pts + 8);
    result = w1_route_trace_leg(&map, (int16_t)word_of(pts), (int16_t)word_of(pts + 2), (int16_t)word_of(pts + 4),
                                (int16_t)word_of(pts + 6), word_of(distance), (int16_t)word_of(city),
                                (int16_t)word_of(cheapest), (int16_t)word_of(allowance),
                                word_of(best) == W1_ROUTE_END, sx, sy, tx, ty, (int16_t)word_of(reverse), route,
                                &cost, &steps);
    put_word_of(steps_route, (uint16_t)steps);
    put_word_of(cost_cell, cost);
    store_words(steps_route + 2, route, W1_ROUTE_WORDS);
    return (uint16_t)result;
}

/* 3257:1160. Best of the forward and the reverse trace between (x1, y1) and (x2, y2): the chosen route goes to
   ds:a3c0 (50 words, 255 when none), its steps to ds:a424 and cost to ds:a4c4 (7fffh when neither trace works);
   the flags ds:a356 (255) and a442 (1) are left as the last trace set them, and the last (reverse) trace leaves
   its step count, route and cost at ds:a35a, a35c and a4bc. Search inputs as for 3257:12ad. */
uint16_t w1b_best_bidirectional_leg(int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t *steps_route,
                                    uint8_t *cost_cell, uint8_t *previous, uint8_t *reverse, uint8_t *chosen,
                                    uint8_t *chosen_steps, uint8_t *chosen_cost, const uint8_t *cheapest,
                                    const uint8_t *allowance, const uint8_t *distance, const uint8_t *city,
                                    const uint8_t *best, const uint8_t *pts, const uint8_t *tiles,
                                    const uint8_t *costs, const uint8_t *classes, const uint8_t *avoid,
                                    const uint8_t *player, uint8_t *dice)
{
    int16_t class_words[128], cost_words[17], route[W1_ROUTE_WORDS], last_route[W1_ROUTE_WORDS];
    int16_t steps, last_steps, found;
    uint16_t cost, last_cost;
    W1PathMap map;

    load_words(class_words, classes, 128);
    memset(&map, 0, sizeof map);
    map.edition = W1C_GAME_EDITION;
    map.tiles = (const uint16_t *)(const void *)(tiles + 0x42);
    map.terrain_classes = class_words;
    map.movement_costs = route_costs(cost_words, costs);
    map.rng = (uint32_t *)(void *)dice;
    map.player = (int16_t)word_of(player);
    map.avoid_stacks = (int16_t)word_of(avoid);
    map.allow_water_destination = (int16_t)word_of(pts + 8);
    found = w1_route_best_leg(&map, (int16_t)word_of(pts), (int16_t)word_of(pts + 2), (int16_t)word_of(pts + 4),
                              (int16_t)word_of(pts + 6), word_of(distance), (int16_t)word_of(city),
                              (int16_t)word_of(cheapest), (int16_t)word_of(allowance),
                              word_of(best) == W1_ROUTE_END, x1, y1, x2, y2, route, &cost, &steps, last_route,
                              &last_cost, &last_steps);
    put_word_of(previous, 0xff);
    put_word_of(reverse, 1);
    put_word_of(steps_route, (uint16_t)last_steps);
    put_word_of(cost_cell, last_cost);
    store_words(steps_route + 2, last_route, W1_ROUTE_WORDS);
    store_words(chosen, route, W1_ROUTE_WORDS);
    put_word_of(chosen_steps, found ? (uint16_t)steps : 0);
    put_word_of(chosen_cost, found ? cost : 0x7fff);
    return 1;
}
