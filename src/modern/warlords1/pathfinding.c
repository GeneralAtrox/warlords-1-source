#include "pathfinding.h"
#include "warlords1.h"
#include <string.h>

typedef struct { int16_t x, y; } Point;
typedef struct {
    int16_t direction[W1_ROUTE_WORDS];
    uint16_t cost;
    int steps;
} Route;
typedef struct {
    const W1PathMap *map;
    Point start, target;
    uint16_t distance;
    int city_target, cheapest, allowance;
    Route best;
} Search;

static const int8_t offsets[9][2] = {
    {0,-1}, {1,-1}, {1,0}, {1,1}, {0,1}, {-1,1}, {-1,0}, {-1,-1}, {0,0}
};
static const Point waypoints[] = {
    {8,102},{17,100},{12,124},{37,121},{57,139},{70,137},{89,126},{53,101},
    {20,90},{28,87},{12,86},{27,66},{77,95},{92,99},{86,50},{99,12},
    {40,49},{24,126},{60,89},{8,45},{80,19},{57,54},{38,62},{61,5},
    {45,58},{55,74},{15,40},{47,93},{40,25},{61,93},{75,97},{13,81},
    {5,97},{75,104},{74,47},{51,44},{74,1}
};

static int same(Point a, Point b) { return a.x == b.x && a.y == b.y; }
static int distance(Point a, Point b) { return w1_lords_distance(a.x, a.y, b.x, b.y); }

static Point neighbor(Point p, int direction)
{
    Point q;
    q.x = (int16_t)(p.x + offsets[direction][0]);
    q.y = (int16_t)(p.y + offsets[direction][1]);
    return q;
}

static uint16_t tile_at(const W1PathMap *map, Point p)
{
    return map->tiles[p.y * W1_MAP_WIDTH + p.x];
}

static int terrain_at(const W1PathMap *map, Point p)
{
    if (p.x < 0 || p.y < 0 || p.x >= W1_MAP_WIDTH || p.y >= W1_MAP_HEIGHT) return W1_ROUTE_END;
    return map->terrain_classes[tile_at(map, p) & 127u];
}

int16_t w1_route_neighbor_terrain(const W1PathMap *map, int16_t x, int16_t y, int16_t terrain[9])
{
    Point center;
    center.x = x; center.y = y;
    for (int i = 0; i < 9; ++i) terrain[i] = (int16_t)terrain_at(map, neighbor(center, i));
    return 1;
}

int16_t w1_step_route_position(int16_t *x, int16_t *y, int16_t direction)
{
    Point at, next;
    at.x = *x; at.y = *y;
    next = neighbor(at, direction);
    /* These are equality checks in both originals, including for input already off the map. */
    if (next.x < 0 || next.x == W1_MAP_WIDTH || next.y < 0 || next.y == W1_MAP_HEIGHT) return 0;
    *x = next.x; *y = next.y;
    return 1;
}

static void empty_route(Route *route)
{
    for (int i = 0; i < W1_ROUTE_WORDS; ++i) route->direction[i] = W1_ROUTE_END;
    route->cost = 0;
    route->steps = 0;
}

int16_t w1_shorten_route(W1Edition edition, int16_t route[W1_ROUTE_WORDS])
{
    /* Later matching entries win. The demo repeats E,S where retail has NE,S. */
    static const uint8_t pairs[32][3] = {
        {0,4,255},{1,5,255},{2,6,255},{3,7,255},{4,0,255},{5,1,255},{6,2,255},{7,3,255},
        {2,7,0},{1,6,0},{7,2,0},{6,1,0},{0,2,1},{2,0,1},{0,3,2},{3,0,2},
        {1,4,2},{4,1,2},{2,4,3},{4,2,3},{3,6,4},{6,3,4},{5,2,4},{2,5,4},
        {6,4,5},{4,6,5},{7,4,6},{4,7,6},{5,0,6},{0,5,6},{0,6,7},{6,0,7}
    };
    int i = 0;
    while (i + 2 < W1_ROUTE_WORDS && route[i] != W1_ROUTE_END) {
        int match = -1;
        for (int j = 31; j >= 0; --j) {
            int a = pairs[j][0], b = pairs[j][1];
            if (edition == W1_DEMO_102 && j == 16) a = 2;
            if (edition == W1_DEMO_102 && j == 17) b = 2;
            if (route[i] == a && route[i+1] == b) { match = j; break; }
        }
        if (match < 0) { ++i; continue; }
        int remove = pairs[match][2] == W1_ROUTE_END ? 2 : 1;
        if (remove == 1) route[i] = pairs[match][2];
        memmove(route + i + 2 - remove, route + i + 2,
                (W1_ROUTE_WORDS - i - 2) * sizeof(route[0]));
        for (int j = W1_ROUTE_WORDS - remove; j < W1_ROUTE_WORDS; ++j) route[j] = W1_ROUTE_END;
        i = 0;
    }
    return 1;
}

static int w1_choose_route_direction(const Search *search, Point at, int direct, int previous, int remaining)
{
    const W1PathMap *map = search->map;
    int passable[8];
    int16_t terrain[9];
    w1_route_neighbor_terrain(map, at.x, at.y, terrain);
    int from_start = distance(search->start, at);
    int from_target = search->city_target ? distance(search->target, at) : 100;
    for (int i = 0; i < 8; ++i) {
        Point p = neighbor(at, i);
        int kind = terrain[i];
        passable[i] = 0;
        if (kind == W1_ROUTE_END) continue;
        uint16_t tile = tile_at(map, p);
        int hostile = ((tile >> 7) & 15u) != (uint16_t)map->player;
        if (map->edition == W1_RETAIL_210 && same(at, search->start) && kind == 10 &&
            search->distance > 3 && hostile) continue;
        int landing = kind >= 1 && kind <= 3 && same(p, search->target) && map->allow_water_destination;
        if (map->movement_costs[kind] == 66 && !landing) continue;
        if (map->avoid_stacks || kind == 10) {
            int limit = map->edition == W1_RETAIL_210 && map->avoid_stacks ? 1 : 2;
            if (search->distance > limit && from_start < 3 && (tile & 0x0800u)) continue;
            if (!map->avoid_stacks && from_target > 3 && hostile) continue;
        }
        passable[i] = 1;
    }
    int direct_ok = passable[direct];
    int previous_ok = previous == W1_ROUTE_END ? 0 : passable[previous];
    for (int j = 3; j <= 5; ++j) {
        passable[(direct+j) & 7] = 0;
        if (previous != W1_ROUTE_END) passable[(previous+j) & 7] = 0;
    }
    if (previous != W1_ROUTE_END) passable[previous] = previous_ok;
    passable[direct] = direct_ok;
    if (search->cheapest && remaining > 2) {
        int best = INT16_MAX;
        for (int i = 0; i < 8; ++i)
            if (passable[i] && terrain[i] != 10 && map->movement_costs[terrain[i]] < best)
                best = map->movement_costs[terrain[i]];
        if (best != INT16_MAX) {
            for (int i = 0; i < 8; ++i)
                if (passable[i] && map->movement_costs[terrain[i]] != best) passable[i] = 0;
        }
    }
    static const int8_t order[5] = {0,1,-1,2,-2};
    for (int j = 0; j < 5; ++j) {
        int i = (direct + order[j]) & 7;
        if (passable[i]) return i;
    }
    int count = 0;
    for (int i = 0; i < 8; ++i) count += passable[i];
    if (!count) return W1_ROUTE_END;
    int draws = 1 + w1_dice(map->rng, 1, 8, -1);
    int i = 0;
    while (draws) { i = (i + 1) & 7; draws -= passable[i]; }
    return i;
}

static int w1_trace_route_leg(const Search *search, Point start, Point target, int reverse, Route *route)
{
    Point at = start;
    int previous = W1_ROUTE_END, retries = 2, steps = 0;
    int limit = distance(start, target);
    limit += limit / 4 + 4;
    if (limit < 10) limit = 10;
    if (search->best.direction[0] == W1_ROUTE_END) limit += search->allowance;
    empty_route(route);
    while (!same(at, target)) {
        int remaining = distance(at, target);
        int direct = w1_lords_direction(at.x, at.y, target.x, target.y);
        if (remaining == 1) previous = W1_ROUTE_END;
        int direction;
        for (;;) {
            direction = w1_choose_route_direction(search, at, direct, previous, remaining);
            if (direction != W1_ROUTE_END) break;
            if (!retries) { route->steps = steps; return 0; }
            --retries;
            previous = W1_ROUTE_END;
        }
        previous = direction;
        w1_step_route_position(&at.x, &at.y, (int16_t)direction);
        route->cost += search->map->movement_costs[terrain_at(search->map, at)];
        if (--limit < remaining || same(at, start)) { route->steps = steps + 1; return 0; }
        if (reverse) {
            memmove(route->direction+1, route->direction, (W1_ROUTE_WORDS-1)*sizeof(int16_t));
            route->direction[0] = (direction + 4) & 7;
        } else if (steps < W1_ROUTE_WORDS) route->direction[steps] = (int16_t)direction;
        ++steps;
    }
    route->steps = steps;
    return 1;
}

static int w1_best_bidirectional_leg(const Search *search, Point a, Point b, Route *leg, Route *last)
{
    Route trial;
    int found = 0;
    empty_route(leg);
    if (w1_trace_route_leg(search, a, b, 0, &trial)) { *leg = trial; found = 1; }
    if (w1_trace_route_leg(search, b, a, 1, &trial)) {
        if (leg->direction[0] == W1_ROUTE_END || trial.cost < leg->cost) *leg = trial;
        found = 1;
    }
    if (last) *last = trial;
    return found;
}

static int w1_keep_cheaper_route(Search *search, const Route *trial, int waypoint)
{
    if (trial->direction[0] == W1_ROUTE_END ||
        (search->best.direction[0] != W1_ROUTE_END && trial->cost >= search->best.cost)) return 0;
    search->best = *trial;
    return waypoint || trial->cost <= 2u * search->distance;
}

static void w1_rank_route_waypoints(const Search *search, int16_t selected[8], int16_t distant[8])
{
    int totals[37];
    for (int i = 0; i < 37; ++i) {
        Point p = waypoints[i];
        totals[i] = 255;
        if ((i == 28 && search->map->edition == W1_DEMO_102) ||
            same(p, search->start) || same(p, search->target) ||
            search->map->movement_costs[terrain_at(search->map, p)] == 66) continue;
        totals[i] = distance(p, search->start) + distance(p, search->target);
    }
    for (int n = 0; n < 8; ++n) {
        int best = -1, score = 10000;
        for (int i = 36; i >= 0; --i) {
            if (totals[i] != 255 && totals[i] < score) { best = i; score = totals[i]; }
        }
        selected[n] = (int16_t)best;
        distant[n] = (int16_t)(best >= 0 && (n > 4 || score >= search->distance + 10));
        if (best >= 0) totals[best] = 255;
    }
}

int16_t w1_build_army_route(const W1PathMap *map, int16_t start_x, int16_t start_y,
                            int16_t target_x, int16_t target_y, int16_t route[W1_ROUTE_WORDS])
{
    Search search;
    Route first, last;
    search.map = map;
    search.start.x = start_x; search.start.y = start_y;
    search.target.x = target_x; search.target.y = target_y;
    search.city_target = terrain_at(map, search.target) == 10;
    search.distance = (uint16_t)distance(search.start, search.target);
    search.allowance = 0;
    empty_route(&search.best);
    if (!same(search.start, search.target)) {
        int accepted = 0;
        for (search.cheapest = 1; search.cheapest >= 0; --search.cheapest) {
            w1_best_bidirectional_leg(&search, search.start, search.target, &first, NULL);
            accepted |= w1_keep_cheaper_route(&search, &first, 0);
        }
        if (!accepted && !(start_x < 20 && start_y < 26) && !(target_x < 20 && target_y < 26)) {
            int16_t selected[8], distant[8];
            w1_rank_route_waypoints(&search, selected, distant);
            for (int n = 0; !accepted && n < 8 && selected[n] >= 0; ++n) {
                for (search.cheapest = 1; !accepted && search.cheapest >= 0; --search.cheapest) {
                    if (distant[n] && search.best.direction[0] != W1_ROUTE_END) continue;
                    Point via = waypoints[selected[n]];
                    search.allowance = 4;
                    w1_best_bidirectional_leg(&search, via, search.target, &last, NULL);
                    if (last.direction[0] == W1_ROUTE_END) continue;
                    search.allowance = 20;
                    w1_best_bidirectional_leg(&search, search.start, via, &first, NULL);
                    if (first.direction[0] == W1_ROUTE_END) continue;
                    first.cost += last.cost;
                    for (int i = 0, j = 0; i < W1_ROUTE_WORDS; ++i)
                        if (first.direction[i] == W1_ROUTE_END) first.direction[i] = last.direction[j++];
                    accepted = w1_keep_cheaper_route(&search, &first, 1);
                }
            }
        }
    }
    memcpy(route, search.best.direction, sizeof(search.best.direction));
    return w1_shorten_route(map->edition, route);
}

int16_t w1_build_selected_route(const W1PathMap *map, const W1Army *selected,
                                int16_t target_x, int16_t target_y, int16_t route[W1_ROUTE_WORDS])
{
    if (!selected) return 0;
    return w1_build_army_route(map, selected->x, selected->y, target_x, target_y, route);
}

typedef struct {
    const W1PathMap *map;
    const W1Army *selected;
    W1ShowMove show;
    void *show_context;
} ArmyRoute;

static void build_for_selection(void *context, int16_t x, int16_t y, int16_t route[W1_ROUTE_WORDS])
{
    ArmyRoute *request = context;
    w1_build_selected_route(request->map, request->selected, x, y, route);
}

static void show_step(void *context)
{
    ArmyRoute *request = context;
    request->show(request->show_context);
}

int16_t w1_execute_ai_move(W1AIMovement *move, const W1PathMap *path, int16_t target_x,
                           int16_t target_y, W1ShowMove show_move, void *context)
{
    ArmyRoute request;
    request.map = path;
    request.selected = move->selection->leader;
    request.show = show_move;
    request.show_context = context;
    return w1_move_ai_towards(move, target_x, target_y, build_for_selection,
                              show_move ? show_step : NULL, &request);
}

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
    empty_route(&search->best);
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
