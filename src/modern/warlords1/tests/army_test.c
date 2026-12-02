#include "army.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* A single arena also fits the 16-bit DOS large model. */
static union {
    W1Army armies[W1_ARMY_SLOTS];
    uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];
} arena;

typedef char check_dos_army_layout[(sizeof(W1Army) == 24 && offsetof(W1Army, flags) == 18) ? 1 : -1];

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "Army test failed on line %d\n", __LINE__); return 1; } } while (0)

int main(void)
{
    int16_t high_water = 1997, upkeep[8] = {0};
    W1Army units[3] = {{0}};
    W1Viewport view = {50, 50, 46, 54, 46, 53};
    W1Selection selection = {0};
    memset(&arena, 0, sizeof(arena));
    arena.armies[0].owner = arena.armies[1999].owner = -1;
    arena.armies[0].strength = 3;
    CHECK(w1_allocate_army_slot(arena.armies, &high_water, 7) == &arena.armies[0]);
    CHECK(high_water == 1997 && arena.armies[0].flags == 1 && arena.armies[0].strength == 3);
    CHECK(w1_allocate_army_slot(arena.armies, &high_water, 1) == &arena.armies[1999]);
    CHECK(high_water == 2000 && arena.armies[1999].destination_y == -1);
    CHECK(w1_allocate_army_slot(arena.armies, &high_water, 2) == NULL);
    arena.armies[0].upkeep = 3;
    upkeep[7] = 10;
    CHECK(w1_release_army_slot(&arena.armies[0], upkeep) == 1);
    CHECK(upkeep[7] == 7 && arena.armies[0].x == -1 && arena.armies[0].owner == -1);
    CHECK(w1_release_army_slot(&arena.armies[0], upkeep) == 1 && upkeep[7] == 7);

    const int tile_count = W1_MAP_WIDTH * W1_MAP_HEIGHT;
    for (int i = 0; i < tile_count; ++i) arena.tiles[i] = 0xa801;
    units[0].x = W1_MAP_WIDTH - 1;
    units[0].y = W1_MAP_HEIGHT - 1;
    units[1] = units[0];
    units[2].x = -1;
    CHECK(w1_rebuild_army_occupancy(arena.tiles, units, 3) == 1);
    for (int i = 0; i < tile_count - 1; ++i) CHECK(arena.tiles[i] == 0xa001);
    CHECK(arena.tiles[tile_count - 1] == 0xa801);

    const W1Army *stack[8];
    int16_t found;
    CHECK(w1_find_army(units, 3, 108, 155, stack, &found) == &units[1]);
    CHECK(found == 2 && stack[1] == &units[0] && stack[2] == NULL);
    CHECK(w1_refresh_tile_occupancy(arena.tiles, units, 3, 108, 155) == 0);
    CHECK(arena.tiles[tile_count - 1] == 0xa801);
    units[0].x = 0;
    CHECK(w1_refresh_army_tile_occupancy(arena.tiles, units, 3, &units[1]) == UINT32_C(0x00180018));
    CHECK(w1_refresh_tile_occupancy(arena.tiles, units, 0, 108, 155) == 0);
    CHECK(arena.tiles[tile_count - 1] == 0xa001);
    CHECK(w1_mark_army_tile_occupied(arena.tiles, &units[1]) == 1);
    CHECK(arena.tiles[tile_count - 1] == 0xa801);

    selection.leader = &units[0];
    units[0].moves = 1;
    CHECK(w1_move_attacking_stack(&selection, &view, 52, 52, 50, 50) == 1);
    CHECK(units[0].moves == -1 && units[0].x == 52 && units[0].y == 52);
    CHECK(view.x == 51 && view.y == 51 && view.right == 55 && view.bottom == 54);
    selection.slot[6] = selection.slot[0] = &units[1];
    selection.group_active = 1;
    selection.group_moves = 6;
    units[1].moves = 7;
    CHECK(w1_move_attacking_stack(&selection, &view, 53, 51, -1, -1) == 1);
    CHECK(units[1].moves == 3 && selection.group_moves == 4 && view.y == 51);
    CHECK(w1_move_attacking_stack(&selection, &view, 108, 155, 108, 155) == 1);
    CHECK(view.left == 104 && view.right == 108 && view.top == 151 && view.bottom == 155);
    return 0;
}
