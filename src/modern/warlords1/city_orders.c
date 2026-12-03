#include "city_orders.h"

int16_t w1_owned_city_on_tile(const W1Production *world, int x, int y)
{
    if ((unsigned)x >= W1_MAP_WIDTH || (unsigned)y >= W1_MAP_HEIGHT) return -1;
    unsigned tile = world->tiles[y * W1_MAP_WIDTH + x] & 127;
    if (tile < 0x56 || tile > 0x79) return -1;
    if (tile % 4 == 0 || tile % 4 == 1) --y;
    if (tile % 4 == 1 || tile % 4 == 3) --x;
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        const W1ProductionCity *city = &world->cities[i];
        if (city->x == x && city->y == y)
            return city->owner == world->player ? (int16_t)i : -1;
    }
    return -1;
}

int w1_open_city_orders(W1CityOrders *orders, const W1Production *world, int16_t city)
{
    if ((unsigned)city >= W1_CITY_COUNT || world->cities[city].owner != world->player) return 0;
    orders->city = city;
    orders->count = 0;
    orders->slot = -1;
    for (int type = 0; type < W1_CITY_UNIT_TYPES && orders->count < W1_CITY_MENU_SLOTS; ++type)
        if (world->cities[city].available[type]) orders->types[orders->count++] = (int16_t)type;
    orders->mode = W1_REVIEW_CITY;
    return 1;
}

int w1_select_city_unit(W1CityOrders *orders, int slot)
{
    if (orders->mode != W1_REVIEW_CITY || slot < 0 || slot >= orders->count) return 0;
    orders->slot = (int16_t)slot;
    return 1;
}

int w1_choose_city_unit(W1CityOrders *orders, int slot)
{
    int repeated = orders->slot == slot;
    if (!w1_select_city_unit(orders, slot)) return 0;
    if (repeated) orders->mode = W1_CITY_UNIT_INFO;
    return 1;
}

int w1_choose_city_vector(W1CityOrders *orders, const W1SavedGame *game)
{
    if (orders->mode != W1_REVIEW_CITY || orders->slot < 0 ||
        orders->types[orders->slot] == W1_PORT_UNIT || game->city_counts[game->production.player] == 1)
        return 0;
    orders->mode = W1_PICK_VECTOR;
    return 1;
}

static int queue_selected(W1CityOrders *orders, W1Edition edition, W1SavedGame *game, int16_t destination)
{
    int side = game->production.player;
    return w1_queue_city_unit(&game->production, orders->city, orders->types[orders->slot], destination,
                              edition == W1_RETAIL_210 && game->enhance[side], &game->player_records[side].gold);
}

enum W1CityOrderResult w1_build_selected_city_unit(W1CityOrders *orders, W1Edition edition, W1SavedGame *game)
{
    if (orders->mode != W1_REVIEW_CITY || orders->slot < 0) return W1_CITY_NO_CHANGE;
    int placed = queue_selected(orders, edition, game, -1);
    w1_close_city_orders(orders);
    return placed ? W1_CITY_ORDER_PLACED : W1_CITY_TOO_EXPENSIVE;
}

enum W1CityOrderResult w1_send_selected_city_unit(W1CityOrders *orders, W1Edition edition,
                                                  W1SavedGame *game, int x, int y)
{
    if (orders->mode != W1_PICK_VECTOR) return W1_CITY_NO_CHANGE;
    int16_t dest = w1_owned_city_on_tile(&game->production, x, y);
    if (dest == -1) return W1_CITY_NO_CHANGE;
    /* The demo's map handler also rejects the sixth display slot, independently of unit type. */
    if (edition == W1_DEMO_102 && orders->slot == 5) return W1_CITY_INVALID_VECTOR;
    if (dest == orders->city) return W1_CITY_SAME_DESTINATION;
    const W1ProductionCity *target = &game->production.cities[dest];
    int incoming = 0;
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        const W1ProductionCity *source = &game->production.cities[i];
        if (source->vector_enabled && source->vector_x == target->x && source->vector_y == target->y &&
            ++incoming == 4) return W1_CITY_VECTOR_LIMIT;
    }
    if (!queue_selected(orders, edition, game, dest)) return W1_CITY_TOO_EXPENSIVE;
    w1_close_city_orders(orders);
    return W1_CITY_ORDER_PLACED;
}

void w1_stop_city_order(W1CityOrders *orders, W1Production *world)
{
    if (orders->mode != W1_REVIEW_CITY) return;
    W1ProductionCity *city = &world->cities[orders->city];
    city->remaining = 0;
    city->vector_enabled = 0;
    w1_close_city_orders(orders);
}

void w1_close_city_orders(W1CityOrders *orders)
{
    orders->mode = W1_CITY_CLOSED;
    orders->city = orders->slot = -1;
    orders->count = 0;
}
