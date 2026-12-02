#include "ai_movement.h"
#include <stdio.h>
#include <string.h>

static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];
static int16_t directions[W1_ROUTE_WORDS];
static int frames;

static void supplied_route(void *context, int16_t x, int16_t y, int16_t out[W1_ROUTE_WORDS])
{
    (void)context; (void)x; (void)y;
    memcpy(out, directions, sizeof(directions));
}

static void count_frame(void *context)
{
    (void)context;
    ++frames;
}

int main(void)
{
    W1Army pool[3] = {{0}};
    static W1Inventory inventory;
    W1Selection team = {0};
    W1AIMovement move = {0};
    int16_t terrain[128] = {0}, costs[12] = {0};
    terrain[2] = 9;
    costs[0] = costs[9] = 2;
    team.leader = &pool[1];
    team.slot[0] = &pool[1];
    team.slot[1] = &pool[2];
    team.group_active = 1;
    team.group_moves = 5;
    for (int i = 0; i < 3; ++i) {
        pool[i].x = pool[i].y = 4;
        pool[i].type = 15;
        pool[i].moves = 5;
    }
    inventory.items[0].location = W1_ITEM_ON_GROUND;
    inventory.items[0].x = inventory.items[0].y = 4;
    tiles[4*109 + 4] = 0x0800;
    tiles[3*109 + 6] = 0x4002;
    move.selection = &team;
    move.armies = pool;
    move.army_count = 3;
    move.inventory = &inventory;
    move.terrain_classes = terrain;
    move.group_costs = costs;
    move.tiles = tiles;
    move.player = 3;
    move.selected_count = 2;
    move.hero_selected = 1;
    directions[0] = directions[1] = 2;
    directions[2] = W1_ROUTE_END;
    if (w1_move_ai_towards(&move, 6, 4, supplied_route, count_frame, NULL) != W1_MOVE_AT_TARGET ||
        team.group_moves != 1 || pool[0].x != 4 || pool[1].x != 6 || pool[2].x != 6 ||
        !((tiles[4*109 + 4] & 0x800u) && (tiles[4*109 + 6] & 0x800u)) ||
        tiles[4*109 + 5] != (3 << 7) || tiles[3*109 + 6] != 0x4005 ||
        inventory.items[0].location != W1_ITEM_CARRIED || inventory.items[0].carrier_slot != 0 ||
        frames != 2) return 1;
    /* The original reports success when the final prospective tile is too expensive. */
    if (w1_move_ai_towards(&move, 7, 4, supplied_route, count_frame, NULL) != W1_MOVE_AT_TARGET ||
        pool[1].x != 6 || move.next_x != 7 || frames != 2) return 2;
    directions[0] = W1_ROUTE_END;
    if (w1_move_ai_towards(&move, 9, 4, supplied_route, NULL, NULL) != W1_MOVE_NO_ROUTE) return 3;
    puts("AI movement, tower ownership and hero pickup passed.");
    return 0;
}
