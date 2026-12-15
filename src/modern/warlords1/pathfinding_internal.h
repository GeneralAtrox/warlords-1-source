#ifndef WARLORDS1_PATHFINDING_INTERNAL_H
#define WARLORDS1_PATHFINDING_INTERNAL_H
#include "pathfinding.h"

/* The route search's working state, shared by pathfinding.c and the flat block-check entry points in
   pathfinding_flat.c (the original keeps it in DOS globals). */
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

void w1_route_clear(Route *route);
int w1_choose_route_direction(const Search *search, Point at, int direct, int previous, int remaining);
int w1_trace_route_leg(const Search *search, Point start, Point target, int reverse, Route *route);
int w1_best_bidirectional_leg(const Search *search, Point a, Point b, Route *leg, Route *last);
int w1_keep_cheaper_route(Search *search, const Route *trial, int waypoint);
void w1_rank_route_waypoints(const Search *search, int16_t selected[8], int16_t distant[8]);
#endif
