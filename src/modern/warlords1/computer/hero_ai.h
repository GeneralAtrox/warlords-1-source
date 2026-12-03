#ifndef WARLORDS1_HERO_AI_H
#define WARLORDS1_HERO_AI_H
#include "strategy.h"

typedef struct {
    const W1StrategyMap *map;
    const W1ExplorationTargets *exploration;
    const uint16_t *tiles;
    const int16_t *terrain_classes, *human, *war_targets;
    const int16_t (*city_links)[W1_CITY_LINKS];
    const int16_t *city_orders, *restricted_cities;
    int16_t player, difficulty, avoid_computer_opponents;
    int16_t out_of_city_order; /* Demo word at DGROUP:3a86, read for city index -1. */
} W1DemoHeroAI;

int16_t w1_select_ai_city(W1Edition edition, const W1DemoHeroAI *ai, int16_t side, int16_t mode,
                          int fly, int16_t x, int16_t y, int16_t *selected);
int16_t w1_demo_select_ai_city(const W1DemoHeroAI *ai, int16_t side, int16_t mode, int fly,
                               int16_t x, int16_t y, int16_t *selected);
int16_t w1_demo_assign_hero_errand(const W1DemoHeroAI *ai, W1Army *hero, uint32_t *rng);
int16_t w1_demo_plan_hero_turn(const W1DemoHeroAI *ai, int16_t slot, int16_t city,
                               int16_t turn, uint32_t *rng);

/* For item orders, the demo also reads beyond its 40-site coordinate table.
 * These two 64 KiB views supply that lookup, including 16-bit address wrap. */
typedef struct {
    const uint8_t *data_segment, *map_segment;
    /* Capacity of map->armies when the caller also supplies unused DOS slots. */
    uint16_t army_capacity;
} W1DemoOrderMemory;
int16_t w1_order_alias_explored(W1Edition edition, int16_t order, const W1DemoOrderMemory *memory,
                                const uint16_t *tiles, const W1Army *armies, int16_t army_count);
void w1_demo_pick_up_tile_items(const W1StrategyMap *map, int16_t x, int16_t y);
/* Returns -1 if the order requires an unavailable DOS segment. */
int16_t w1_demo_order_expired(const W1DemoHeroAI *ai, const W1DemoOrderMemory *memory, int16_t order);
int16_t w1_demo_plan_special_army(const W1DemoHeroAI *ai, const int16_t city_unit_types[W1_CITY_COUNT],
                                  int16_t slot, int16_t city, int16_t turn, uint32_t *rng);
/* Returns -1 before changing orders or RNG when an order needs a DOS segment. */
int16_t w1_demo_plan_special_and_hero_orders(const W1DemoHeroAI *ai, const W1DemoOrderMemory *memory,
                                             const int16_t city_unit_types[W1_CITY_COUNT],
                                             W1RuinPreferences *preferences, int16_t *current_city,
                                             int16_t turn, uint32_t *rng);
#endif
