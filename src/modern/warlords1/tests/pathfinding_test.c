#include "pathfinding.h"
#include <stdio.h>

static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];
static int16_t route[W1_ROUTE_WORDS];

int main(void)
{
    W1PathMap map = {0};
    W1Selection group = {0};
    W1AIMovement move = {0};
    W1Army unit = {0};
    int16_t terrain[128] = {0}, costs[12] = {0};
    uint32_t rng = 19;
    map.tiles = tiles;
    map.terrain_classes = terrain;
    map.movement_costs = costs;
    map.rng = &rng;
    costs[0] = 2;
    unit.x = unit.y = 12;
    unit.moves = 7;
    group.leader = &unit;
    group.group_moves = 7;
    move.selection = &group;
    move.armies = &unit;
    move.army_count = move.selected_count = 1;
    move.tiles = tiles;
    move.terrain_classes = terrain;
    move.group_costs = costs;
    for (int e = 0; e < 2; ++e) {
        map.edition = (W1Edition)e;
        for (int i = 0; i < W1_ROUTE_WORDS; ++i) route[i] = 88;
        if (w1_build_selected_route(&map, NULL, 14, 12, route) || route[0] != 88) return 1;
        if (!w1_build_selected_route(&map, &unit, 14, 12, route) ||
            route[0] != 2 || route[1] != 2 || route[2] != W1_ROUTE_END) return 2;
        route[0] = 1; route[1] = 4; route[2] = W1_ROUTE_END;
        w1_shorten_route(map.edition, route);
        if (e == W1_RETAIL_210 && (route[0] != 2 || route[1] != W1_ROUTE_END)) return 3;
        if (e == W1_DEMO_102 && (route[0] != 1 || route[1] != 4)) return 4;
    }
    if (w1_execute_ai_move(&move, &map, 14, 12, NULL, NULL) != W1_MOVE_AT_TARGET ||
        unit.x != 14 || unit.y != 12 || unit.moves != 3 || group.group_moves != 3 ||
        tiles[12*109 + 14] != 0x0800 || rng != 19) return 5;
    puts("Native route construction and army movement passed.");
    return 0;
}
