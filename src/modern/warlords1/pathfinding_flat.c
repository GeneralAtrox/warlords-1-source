#include "pathfinding_internal.h"
#include "warlords1.h"
#include <string.h>

/* Flat entry points for the block-form checks of the original's route builders (their state is in DOS globals). */
static void init_block_search(Search *search, const W1PathMap *map, const int16_t at[4], uint16_t distance,
                              int16_t city_target, int16_t cheapest, int16_t allowance, int16_t best_empty)
{
    memset(search, 0, sizeof *search);
    search->map = map;
    search->start.x = at[0]; search->start.y = at[1];
    search->target.x = at[2]; search->target.y = at[3];
    search->distance = distance; search->city_target = city_target;
    search->cheapest = cheapest; search->allowance = allowance;
    w1_route_clear(&search->best);
    if (!best_empty) search->best.direction[0] = 0;
}

int16_t w1_route_keep_cheaper(int16_t best[W1_ROUTE_WORDS], uint16_t *best_cost, const int16_t trial[W1_ROUTE_WORDS],
                              uint16_t trial_cost, uint16_t distance, int16_t waypoint)
{
    Search search;
    Route candidate;
    int16_t accepted;
    memset(&search, 0, sizeof search);
    memcpy(search.best.direction, best, sizeof search.best.direction);
    search.best.cost = *best_cost; search.distance = distance;
    memcpy(candidate.direction, trial, sizeof candidate.direction);
    candidate.cost = trial_cost;
    accepted = (int16_t)w1_keep_cheaper_route(&search, &candidate, waypoint);
    memcpy(best, search.best.direction, sizeof search.best.direction); *best_cost = search.best.cost;
    return accepted;
}

void w1_route_rank_waypoints(const W1PathMap *map, int16_t start_x, int16_t start_y, int16_t target_x,
                             int16_t target_y, int16_t selected[8], int16_t distant[8])
{
    Search search;
    const int16_t at[4] = { start_x, start_y, target_x, target_y };
    init_block_search(&search, map, at, (uint16_t)w1_lords_distance(start_x, start_y, target_x, target_y), 0, 0, 0, 1);
    w1_rank_route_waypoints(&search, selected, distant);
}

int16_t w1_route_trace_leg(const W1PathMap *map, int16_t start_x, int16_t start_y, int16_t target_x, int16_t target_y,
                           uint16_t distance, int16_t city_target, int16_t cheapest, int16_t allowance,
                           int16_t best_empty, int16_t leg_x, int16_t leg_y, int16_t leg_target_x,
                           int16_t leg_target_y, int16_t reverse, int16_t route[W1_ROUTE_WORDS], uint16_t *cost,
                           int16_t *steps)
{
    Search search;
    Route leg;
    Point from = { leg_x, leg_y }, to = { leg_target_x, leg_target_y };
    const int16_t at[4] = { start_x, start_y, target_x, target_y };
    int16_t result;
    init_block_search(&search, map, at, distance, city_target, cheapest, allowance, best_empty);
    result = (int16_t)w1_trace_route_leg(&search, from, to, reverse, &leg);
    memcpy(route, leg.direction, sizeof leg.direction);
    *cost = leg.cost;
    *steps = (int16_t)leg.steps;
    return result;
}

int16_t w1_route_best_leg(const W1PathMap *map, int16_t start_x, int16_t start_y, int16_t target_x, int16_t target_y,
                          uint16_t distance, int16_t city_target, int16_t cheapest, int16_t allowance,
                          int16_t best_empty, int16_t ax, int16_t ay, int16_t bx, int16_t by,
                          int16_t route[W1_ROUTE_WORDS], uint16_t *cost, int16_t *steps,
                          int16_t last_route[W1_ROUTE_WORDS], uint16_t *last_cost, int16_t *last_steps)
{
    Search search;
    Route leg, last;
    Point a = { ax, ay }, b = { bx, by };
    const int16_t at[4] = { start_x, start_y, target_x, target_y };
    int16_t found;
    init_block_search(&search, map, at, distance, city_target, cheapest, allowance, best_empty);
    found = (int16_t)w1_best_bidirectional_leg(&search, a, b, &leg, &last);
    memcpy(route, leg.direction, sizeof leg.direction);
    memcpy(last_route, last.direction, sizeof last.direction);
    *cost = leg.cost; *steps = (int16_t)leg.steps; *last_cost = last.cost; *last_steps = (int16_t)last.steps;
    return found;
}

int16_t w1_route_choose_direction(const W1PathMap *map, int16_t start_x, int16_t start_y, int16_t target_x,
                                  int16_t target_y, uint16_t distance, int16_t city_target, int16_t cheapest, int16_t x,
                                  int16_t y, int16_t direct, int16_t previous, int16_t remaining)
{
    Search search;
    Point at = { x, y };
    const int16_t points[4] = { start_x, start_y, target_x, target_y };
    init_block_search(&search, map, points, distance, city_target, cheapest, 0, 1);
    return (int16_t)w1_choose_route_direction(&search, at, direct, previous, remaining);
}
