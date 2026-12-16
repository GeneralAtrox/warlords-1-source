#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_words.h"
#include "legacy_p3c_b3.h"

/* Block-form wrappers (lane 4B, retail 2.10) over the live route planner. The original keeps the search in DOS
   globals: ds:a43c points to the start and target words and the water-landing flag, ds:a358 to the 50-word route;
   the tile map is behind the segment word ds:93aah (from offset 42h, 109 words a row), the twelve movement costs
   behind ds:93ach, the terrain classes are the 128 words at ds:3934h, and the dice use the C run-time generator
   state at ds:8fa2h. */

void load_words_p3c3(int16_t *out, const uint8_t *bytes, int count)
{
    int i;

    for (i = 0; i < count; ++i) {
        out[i] = (int16_t)w1b_word(bytes, 0, (uint16_t)(2 * i));
    }
}

static void store_words_p3c3(uint8_t *bytes, const int16_t *in, int count)
{
    int i;

    for (i = 0; i < count; ++i) {
        w1b_put(bytes, 0, (uint16_t)(2 * i), (uint16_t)in[i]);
    }
}

void load_map_p3c3(RouteMapP3c3 *route, const uint8_t *tiles, const uint8_t *costs, const uint8_t *classes,
                   const uint8_t *dice, int16_t player, int16_t avoid, int16_t water)
{
    memset(route, 0, sizeof *route);
    load_words_p3c3(route->classes, classes, 128);
    load_words_p3c3(route->costs, costs, 16);
    route->rng = (uint32_t)w1b_word(dice, 0, 0) | (uint32_t)w1b_word(dice, 0, 2) << 16;
    route->map.edition = W1C_GAME_EDITION;
    route->map.tiles = (const uint16_t *)(const void *)tiles;
    route->map.terrain_classes = route->classes;
    route->map.movement_costs = route->costs;
    route->map.rng = &route->rng;
    route->map.player = player;
    route->map.avoid_stacks = avoid;
    route->map.allow_water_destination = water;
}

void store_dice_p3c3(uint8_t *dice, uint32_t state)
{
    w1b_put(dice, 0, 0, (uint16_t)state);
    w1b_put(dice, 0, 2, (uint16_t)(state >> 16));
}

/* 3257:158b. One step of a route leg from (x, y): the live direction choice, with the leg's state in globals:
   direct direction ds:a4a8, previous step a440, steps left a4c0, cheapest flag a43a, search distance a4c2, city
   target a4c6. The choice goes to a354 (255 when no neighbour is passable) and, when there is one, to a440 (and to
   the leg's first step a4cc when a440 was 255); a4ca is reset to 255 and the neighbour terrain table (3257:1d43)
   is left at ds:b6c2. */
uint16_t w1b_choose_route_direction(int16_t x, int16_t y, uint8_t *chosen, uint8_t *previous, uint8_t *first,
                                    uint8_t *retry, uint8_t *terrain, const uint8_t *direct, const uint8_t *remaining,
                                    const uint8_t *cheapest, const uint8_t *distance, const uint8_t *city,
                                    const uint8_t *pts, const uint8_t *tiles, const uint8_t *costs,
                                    const uint8_t *classes, const uint8_t *avoid, const uint8_t *player, uint8_t *dice)
{
    RouteMapP3c3 route;
    int16_t neighbours[9], choice;
    uint16_t last = w1b_word(previous, 0, 0);

    load_map_p3c3(&route, tiles, costs, classes, dice, (int16_t)w1b_word(player, 0, 0),
                  (int16_t)w1b_word(avoid, 0, 0), (int16_t)w1b_word(pts, 0, 8));
    w1_route_neighbor_terrain(&route.map, x, y, neighbours);
    store_words_p3c3(terrain, neighbours, 9);
    choice = w1_route_choose_direction(&route.map, (int16_t)w1b_word(pts, 0, 0), (int16_t)w1b_word(pts, 0, 2),
                                       (int16_t)w1b_word(pts, 0, 4), (int16_t)w1b_word(pts, 0, 6),
                                       w1b_word(distance, 0, 0), (int16_t)w1b_word(city, 0, 0),
                                       (int16_t)w1b_word(cheapest, 0, 0), x, y, (int16_t)w1b_word(direct, 0, 0),
                                       (int16_t)last, (int16_t)w1b_word(remaining, 0, 0));
    store_dice_p3c3(dice, route.rng);
    w1b_put(chosen, 0, 0, (uint16_t)choice);
    if (choice != W1_ROUTE_END) {
        if (last == W1_ROUTE_END)
            w1b_put(first, 0, 0, (uint16_t)choice);
        w1b_put(previous, 0, 0, (uint16_t)choice);
    }
    w1b_put(retry, 0, 0, W1_ROUTE_END);
    return 1;
}

/* The twelve terrain costs the planner reads behind ds:93ach: the group's (ds:cfa8h) when a group is moving
   (ds:377ch), else the unit type's row of the 16-row table ds:37b4h, as the live callers pick them. */
void pick_costs_p3c3(uint8_t *costs, const uint8_t *group, const uint8_t *group_costs, const uint8_t *types,
                     uint16_t type)
{
    const uint8_t *row = w1b_word(group, 0, 0) ? group_costs : types + 0x18u * type;

    memcpy(costs, row, 24);
}

/* Runs the live planner (from the leader, or from (sx, sy) when `leader` is null) on the map in the globals and
   puts the 50 route words and the dice state back. */
int16_t route_p3c3(const W1Army *leader, int16_t sx, int16_t sy, int16_t tx, int16_t ty, int16_t water,
                   uint8_t *route, const uint8_t *tiles, const uint8_t *costs, const uint8_t *classes,
                   const uint8_t *avoid, const uint8_t *player, uint8_t *dice)
{
    RouteMapP3c3 map;
    int16_t words[W1_ROUTE_WORDS], result;

    load_map_p3c3(&map, tiles, costs, classes, dice, (int16_t)w1b_word(player, 0, 0), (int16_t)w1b_word(avoid, 0, 0),
                  water);
    if (leader)
        result = w1_build_selected_route(&map.map, leader, tx, ty, words);
    else
        result = w1_build_army_route(&map.map, sx, sy, tx, ty, words);
    store_words_p3c3(route, words, W1_ROUTE_WORDS);
    store_dice_p3c3(dice, map.rng);
    return result;
}

/* 3257:0957. Plans the route for the start, target, water flag and unit type words at `pts` (a near pointer the
   original keeps in ds:a43c) into the 50 words at `route` (kept in ds:a358): the live w1_build_army_route. The
   search's own state (ds:a354..a4cc, b6c2) is scratch of the 3257 route routines, which set it before reading. */
uint16_t w1b_build_army_route(uint16_t pts_at, uint16_t route_at, uint8_t *pts_cell, uint8_t *route_cell,
                              const uint8_t *pts, uint8_t *route, uint8_t *costs, const uint8_t *group,
                              const uint8_t *group_costs, const uint8_t *types, const uint8_t *tiles,
                              const uint8_t *classes, const uint8_t *avoid, const uint8_t *player, uint8_t *dice)
{
    w1b_put(pts_cell, 0, 0, pts_at);
    w1b_put(route_cell, 0, 0, route_at);
    pick_costs_p3c3(costs, group, group_costs, types, w1b_word(pts, 0, 0xa));
    return (uint16_t)route_p3c3(NULL, (int16_t)w1b_word(pts, 0, 0), (int16_t)w1b_word(pts, 0, 2),
                                (int16_t)w1b_word(pts, 0, 4), (int16_t)w1b_word(pts, 0, 6),
                                (int16_t)w1b_word(pts, 0, 8), route, tiles, costs, classes, avoid, player, dice);
}

/* 3257:08b7. The route from the selected leader (far pointer ds:b2e2) to (tx, ty) with the water-landing flag; the
   unit type is the leader's. Zero, and nothing planned, without a leader. */
uint16_t w1b_build_selected_route(int16_t tx, int16_t ty, uint8_t *route, int16_t water, uint8_t **leader_cell,
                                  uint8_t *costs, const uint8_t *group, const uint8_t *group_costs,
                                  const uint8_t *types, const uint8_t *tiles, const uint8_t *classes,
                                  const uint8_t *avoid, const uint8_t *player, uint8_t *dice)
{
    const W1Army *leader = leader_cell ? (const W1Army *)(const void *)*leader_cell : NULL;
    RouteMapP3c3 map;
    int16_t words[W1_ROUTE_WORDS], result;

    /* Keep the live call in this adapter for both cases so the checker redirects both. */
    if (leader)
        pick_costs_p3c3(costs, group, group_costs, types, (uint16_t)(int16_t)leader->type);
    load_words_p3c3(words, route, W1_ROUTE_WORDS);
    load_map_p3c3(&map, tiles, costs, classes, dice, (int16_t)w1b_word(player, 0, 0), (int16_t)w1b_word(avoid, 0, 0),
                  water);
    result = w1_build_selected_route(&map.map, leader, tx, ty, words);
    store_words_p3c3(route, words, W1_ROUTE_WORDS);
    store_dice_p3c3(dice, map.rng);
    return (uint16_t)result;
}
