#ifndef WARLORDS1_STRATEGY_H
#define WARLORDS1_STRATEGY_H

#include "cities.h"
#include "inventory.h"

typedef struct {
    const W1City *cities;
    const int8_t *defense_levels;
    W1Army *armies;
    int16_t army_count;
    const int16_t *movement_classes;
    const int16_t *defense_bonuses;
    const int16_t *hero_bonuses;
    W1Inventory *inventory;
} W1StrategyMap;

int16_t w1_region_army_strength(const W1StrategyMap *map, int16_t x, int16_t y,
                                int8_t owner, int16_t *count);
int16_t w1_city_region_strength(const W1StrategyMap *map, int16_t city_number,
                                int16_t *count, int include_defense);
int16_t w1_assign_warlord_strike(const W1StrategyMap *map, W1Army *hero, uint8_t player,
                                 int16_t difficulty, int16_t war_target, const int16_t human[8],
                                 uint32_t *rng);

typedef struct {
    const W1Ruin *ruins;
    const W1RuinPreferences *preferences;
    const W1MagicItem *items;
    int16_t seer_used, oracle_used;
} W1ExplorationTargets;

int16_t w1_assign_hero_errand(const W1StrategyMap *map, const W1ExplorationTargets *targets,
                              W1Army *hero, uint8_t player, int16_t difficulty,
                              int16_t war_target, const int16_t human[8], uint32_t *rng);

#endif
