#include "production.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

static W1Production world;
typedef char city_layout[(sizeof(W1ProductionCity) == 100 && offsetof(W1ProductionCity, vector_enabled) == 84) ? 1 : -1];
#define CHECK(test) do { if (!(test)) { fprintf(stderr, "Production test failed on line %d\n", __LINE__); return 1; } } while (0)

int main(void)
{
    world.armies = calloc(W1_ARMY_SLOTS, sizeof(*world.armies));
    world.tiles = calloc(W1_MAP_WIDTH * W1_MAP_HEIGHT, sizeof(*world.tiles));
    CHECK(world.armies && world.tiles);
    for (int i = 0; i < W1_ARMY_SLOTS; ++i) {
        world.armies[i].owner = -1;
        world.armies[i].x = world.armies[i].y = -1;
    }
    W1ProductionCity *city = &world.cities[4], *destination = &world.cities[5];
    city->x = 14; city->y = 24; destination->x = 18; destination->y = 31;
    city->owner = destination->owner = world.player = 1;
    city->unit_type = 2;
    city->remaining = 2;
    city->vector_enabled = 1;
    city->vector_x = destination->x; city->vector_y = destination->y;
    city->cost[2] = 7; city->strength[2] = 6; city->moves[2] = 14;
    world.serials[4][2] = INT16_MAX;
    CHECK(w1_advance_city_production(&world) == 1 && city->remaining == 1 && city->elapsed == 1);
    CHECK(w1_advance_city_production(&world) == 1 && world.high_water == 1 && city->remaining == 0);
    W1Army *recruit = &world.armies[0];
    CHECK(recruit->serial == INT16_MAX && world.serials[4][2] == INT16_MIN);
    CHECK(recruit->type == 2 && recruit->home_city == 4 && recruit->destination_x == 5 && recruit->destination_y == 100);
    CHECK(recruit->moves == 14 && recruit->strength == 6 && recruit->upkeep == 3 && world.upkeep[1] == 3);
    CHECK(w1_advance_city_production(&world) == 1 && recruit->destination_y == 101 && recruit->x == -1);
    CHECK(w1_advance_city_production(&world) == 1 && recruit->destination_y == -1);
    CHECK(recruit->x == 18 && recruit->y == 31 && world.tiles[31 * W1_MAP_WIDTH + 18] == 0x0800);
    city->unit_type = W1_PORT_UNIT; city->port = 3; city->remaining = 1; city->vector_enabled = 0;
    world.port_dx[3] = -1; world.port_dy[3] = 2;
    CHECK(w1_advance_city_production(&world) == 1 && world.high_water == 2);
    CHECK(world.armies[1].x == 13 && world.armies[1].y == 26 && world.tiles[26 * W1_MAP_WIDTH + 13] == 0x0880);
    free(world.tiles);
    free(world.armies);
    return 0;
}
