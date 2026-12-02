#include "city_orders.h"
#include <stdio.h>
#include <stdlib.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "City order check failed at line %d\n", __LINE__); return 1; } } while (0)

static W1SavedGame game;

static int check_orders(W1Edition edition)
{
    W1Production *world = &game.production;
    W1ProductionCity *source = &world->cities[0], *target = &world->cities[1];
    W1CityOrders menu = {0};
    int16_t *gold = &game.player_records[1].gold;
    world->player = source->owner = target->owner = 1;
    source->x = 2;
    source->y = 3;
    target->x = 8;
    target->y = 9;
    source->available[2] = source->available[W1_PORT_UNIT] = 1;
    source->cost[2] = 12;
    source->build_time[2] = 5;
    game.enhance[1] = 1;
    for (int i = 0; i < 4; ++i) {
        int x = target->x + i % 2, y = target->y + i / 2;
        world->tiles[y * W1_MAP_WIDTH + x] = 0x56 + i;
        CHECK(w1_owned_city_on_tile(world, x, y) == 1);
    }
    CHECK(w1_owned_city_on_tile(world, -1, 0) == -1);
    CHECK(!w1_open_city_orders(&menu, world, 2));
    CHECK(w1_open_city_orders(&menu, world, 0));
    CHECK(menu.count == 2 && !w1_select_city_unit(&menu, 2));
    game.city_counts[1] = 2;
    CHECK(w1_select_city_unit(&menu, 1) && !w1_choose_city_vector(&menu, &game));
    CHECK(w1_select_city_unit(&menu, 0));
    game.city_counts[1] = 1;
    CHECK(!w1_choose_city_vector(&menu, &game));
    game.city_counts[1] = 2;
    CHECK(w1_choose_city_vector(&menu, &game));
    for (int i = 2; i < 6; ++i) {
        world->cities[i].vector_enabled = 1;
        world->cities[i].vector_x = target->x;
        world->cities[i].vector_y = target->y;
    }
    *gold = 12;
    CHECK(w1_send_selected_city_unit(&menu, edition, &game, 9, 10) == W1_CITY_VECTOR_LIMIT);
    CHECK(*gold == 12 && menu.mode == W1_PICK_VECTOR);
    world->cities[5].vector_enabled = 0;
    *gold = 11;
    CHECK(w1_send_selected_city_unit(&menu, edition, &game, 8, 9) == W1_CITY_TOO_EXPENSIVE);
    CHECK(*gold == 11 && !source->vector_enabled);
    *gold = 12;
    CHECK(w1_send_selected_city_unit(&menu, edition, &game, 8, 9) == W1_CITY_ORDER_PLACED);
    CHECK(*gold == 0 && source->remaining == (edition == W1_RETAIL_210 ? 3 : 5));
    CHECK(source->vector_enabled && source->vector_x == 8 && source->vector_y == 9);
    CHECK(w1_open_city_orders(&menu, world, 0));
    w1_stop_city_order(&menu, world);
    CHECK(!source->remaining && !source->vector_enabled && menu.mode == W1_CITY_CLOSED);
    return 0;
}

int main(void)
{
    game.production.tiles = calloc(W1_MAP_WIDTH * W1_MAP_HEIGHT, sizeof(*game.production.tiles));
    CHECK(game.production.tiles);
    int result = check_orders(W1_RETAIL_210) || check_orders(W1_DEMO_102);
    free(game.production.tiles);
    return result;
}
