#ifndef WARLORDS1_CONSTRUCTION_H
#define WARLORDS1_CONSTRUCTION_H

#include "savegame.h"

enum W1Construction { W1_NO_CONSTRUCTION, W1_BUILD_TOWER, W1_IMPROVE_CITY, W1_RAZE_TOWER, W1_RAZE_CITY };
enum W1ConstructionRequest {
    W1_CONSTRUCTION_READY, W1_SELECT_ARMY, W1_FOREIGN_SITE, W1_TOWERS_REQUIRE_PLAINS,
    W1_ONLY_RAZE_CITY_OR_TOWER, W1_MAX_DEFENSE, W1_CONSTRUCTION_TOO_EXPENSIVE, W1_DEMO_RAZE_DISABLED
};

typedef struct {
    enum W1Construction action;
    int16_t x, y, city, price;
} W1ConstructionOrder;

enum W1ConstructionRequest w1_offer_construction(W1ConstructionOrder *order, const W1SavedGame *game,
    const W1Army *leader, const int16_t terrain[128], const int16_t prices[11]);
enum W1ConstructionRequest w1_offer_razing(W1ConstructionOrder *order, W1Edition edition,
    const W1SavedGame *game, const W1Army *leader, const int16_t terrain[128]);
void w1_build_fortification(W1ConstructionOrder *order, W1SavedGame *game);
int16_t w1_raze_fortification(W1ConstructionOrder *order, W1Edition edition, W1SavedGame *game);
#endif
