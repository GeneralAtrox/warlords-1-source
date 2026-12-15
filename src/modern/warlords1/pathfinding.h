#ifndef WARLORDS1_PATHFINDING_H
#define WARLORDS1_PATHFINDING_H
#include "ai_movement.h"
#include "gameplay.h"

typedef struct {
    W1Edition edition;
    const uint16_t *tiles;
    const int16_t *terrain_classes;
    const int16_t *movement_costs; /* The selected unit or group's 12 terrain costs. */
    uint32_t *rng;
    int16_t player, avoid_stacks, allow_water_destination;
} W1PathMap;

int16_t w1_build_army_route(const W1PathMap *map, int16_t start_x, int16_t start_y,
                            int16_t target_x, int16_t target_y, int16_t route[W1_ROUTE_WORDS]);
int16_t w1_shorten_route(W1Edition edition, int16_t route[W1_ROUTE_WORDS]);
int16_t w1_build_selected_route(const W1PathMap *map, const W1Army *selected,
                                int16_t target_x, int16_t target_y, int16_t route[W1_ROUTE_WORDS]);
int16_t w1_route_neighbor_terrain(const W1PathMap *map, int16_t x, int16_t y, int16_t terrain[9]);
int16_t w1_step_route_position(int16_t *x, int16_t *y, int16_t direction);
int16_t w1_execute_ai_move(W1AIMovement *move, const W1PathMap *path, int16_t target_x,
                           int16_t target_y, W1ShowMove show_move, void *context);
int16_t w1_route_keep_cheaper(int16_t best[W1_ROUTE_WORDS], uint16_t *best_cost, const int16_t trial[W1_ROUTE_WORDS],
                              uint16_t trial_cost, uint16_t distance, int16_t waypoint);
void w1_route_rank_waypoints(const W1PathMap *map, int16_t start_x, int16_t start_y, int16_t target_x,
                             int16_t target_y, int16_t selected[8], int16_t distant[8]);
int16_t w1_route_trace_leg(const W1PathMap *map, int16_t start_x, int16_t start_y, int16_t target_x, int16_t target_y,
                           uint16_t distance, int16_t city_target, int16_t cheapest, int16_t allowance,
                           int16_t best_empty, int16_t leg_x, int16_t leg_y, int16_t leg_target_x,
                           int16_t leg_target_y, int16_t reverse, int16_t route[W1_ROUTE_WORDS], uint16_t *cost,
                           int16_t *steps);
int16_t w1_route_best_leg(const W1PathMap *map, int16_t start_x, int16_t start_y, int16_t target_x, int16_t target_y,
                          uint16_t distance, int16_t city_target, int16_t cheapest, int16_t allowance,
                          int16_t best_empty, int16_t ax, int16_t ay, int16_t bx, int16_t by,
                          int16_t route[W1_ROUTE_WORDS], uint16_t *cost, int16_t *steps,
                          int16_t last_route[W1_ROUTE_WORDS], uint16_t *last_cost, int16_t *last_steps);
int16_t w1_route_choose_direction(const W1PathMap *map, int16_t start_x, int16_t start_y, int16_t target_x,
                                  int16_t target_y, uint16_t distance, int16_t city_target, int16_t cheapest, int16_t x,
                                  int16_t y, int16_t direct, int16_t previous, int16_t remaining);
#endif
