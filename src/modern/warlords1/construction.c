#include "construction.h"
#include "city_strategy.h"

static int selected_tile(W1ConstructionOrder *order, const W1Army *leader)
{
    order->action = W1_NO_CONSTRUCTION;
    order->city = -1;
    order->price = 0;
    if (!leader || (unsigned)leader->x >= W1_MAP_WIDTH || (unsigned)leader->y >= W1_MAP_HEIGHT) return 0;
    order->x = leader->x;
    order->y = leader->y;
    return 1;
}

enum W1ConstructionRequest w1_offer_construction(W1ConstructionOrder *order, const W1SavedGame *game,
    const W1Army *leader, const int16_t terrain[128], const int16_t prices[11])
{
    if (!selected_tile(order, leader)) return W1_SELECT_ARMY;
    const W1Production *world = &game->production;
    int ground = terrain[world->tiles[order->y * W1_MAP_WIDTH + order->x] & 127];
    enum W1Construction action;
    if (ground == 10) {
        for (int i = 0; i < W1_CITY_COUNT; ++i) {
            const W1ProductionCity *city = &world->cities[i];
            if ((city->x != order->x && city->x != order->x - 1) ||
                (city->y != order->y && city->y != order->y - 1)) continue;
            if (city->owner != world->player) return W1_FOREIGN_SITE;
            if (city->defense < 0 || city->defense >= 10) return W1_MAX_DEFENSE;
            order->city = (int16_t)i;
            order->price = prices[city->defense + 1];
            break;
        }
        if (order->city < 0) return W1_FOREIGN_SITE;
        action = W1_IMPROVE_CITY;
    } else if (ground == 7) {
        order->price = 100;
        action = W1_BUILD_TOWER;
    } else return W1_TOWERS_REQUIRE_PLAINS;
    if (game->player_records[world->player].gold < order->price) return W1_CONSTRUCTION_TOO_EXPENSIVE;
    order->action = action;
    return W1_CONSTRUCTION_READY;
}

enum W1ConstructionRequest w1_offer_razing(W1ConstructionOrder *order, W1Edition edition,
    const W1SavedGame *game, const W1Army *leader, const int16_t terrain[128])
{
    order->action = W1_NO_CONSTRUCTION;
    if (edition == W1_DEMO_102) return W1_DEMO_RAZE_DISABLED;
    if (!selected_tile(order, leader)) return W1_SELECT_ARMY;
    uint16_t tile = game->production.tiles[order->y * W1_MAP_WIDTH + order->x];
    if (((tile >> 7) & 15) != game->production.player) return W1_FOREIGN_SITE;
    int ground = terrain[tile & 127];
    if (ground != 9 && ground != 10) return W1_ONLY_RAZE_CITY_OR_TOWER;
    order->action = ground == 9 ? W1_RAZE_TOWER : W1_RAZE_CITY;
    return W1_CONSTRUCTION_READY;
}

void w1_build_fortification(W1ConstructionOrder *order, W1SavedGame *game)
{
    W1Production *world = &game->production;
    if (order->action == W1_IMPROVE_CITY) {
        ++world->cities[order->city].defense;
    } else if (order->action == W1_BUILD_TOWER) {
        uint16_t *tile = &world->tiles[order->y * W1_MAP_WIDTH + order->x];
        *tile = (uint16_t)((*tile & 0xff80) | (world->player + 2));
    } else return;
    game->player_records[world->player].gold -= order->price;
    order->action = W1_NO_CONSTRUCTION;
}

/* Returns the city razed (-1 for a tower or no city), the index the retail UI names in its captions. */
int16_t w1_raze_fortification(W1ConstructionOrder *order, W1Edition edition, W1SavedGame *game)
{
    int16_t city = -1;
    if (order->action == W1_RAZE_CITY)
        city = w1_raze_city(edition, game, order->x, order->y);
    else if (order->action == W1_RAZE_TOWER) {
        uint16_t *tile = &game->production.tiles[order->y * W1_MAP_WIDTH + order->x];
        *tile = (uint16_t)((*tile & 0xff80) | 12);
    }
    order->action = W1_NO_CONSTRUCTION;
    return city;
}
