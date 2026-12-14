#ifndef WARLORDS1_CITY_REINFORCEMENTS_H
#define WARLORDS1_CITY_REINFORCEMENTS_H
#include "city_strategy.h"
#include "army_dispatch.h"
#include "offensive_orders.h"

typedef struct {
    uint8_t incoming[W1_CITY_COUNT], roles[W1_CITY_COUNT];
    int16_t strength[W1_CITY_COUNT];
    int16_t demo_enhanced, last_quick_unit;
    W1OffensiveSearch offensive;
    int16_t have_demo_expansion_movement, demo_expansion_movement;
} W1Reinforcements;

/* The retail 29b2:1484 predicate with the opposite polarity: nonzero when a roster unit qualifies. */
int capable_roster(const W1ProductionCity *city, const int16_t *movement, int required);
void w1_assess_reinforcement_cities(W1SavedGame *game, W1ComputerContext *ai, int16_t source,
                                    int assault, W1Reinforcements *supply);
void w1_queue_quick_defender(W1SavedGame *game, const W1ComputerContext *ai, int16_t city);
void w1_order_city_reinforcements(W1Edition edition, W1SavedGame *game, W1ComputerContext *ai,
                                 const W1CityStrategyRules *rules, W1CityPlanning *plan,
                                 W1Reinforcements *supply, uint32_t *rng);
void w1_fill_unguarded_city_production(W1Edition edition, W1SavedGame *game,
                                       const W1ComputerContext *ai, W1Reinforcements *supply);
int w1_prepare_retail_special_orders(W1TurnController *turn, W1ComputerContext *ai);
enum W1TurnPhase w1_issue_computer_production(W1TurnController *turn, W1ComputerContext *ai,
                                            const W1CityStrategyRules *rules, W1CityPlanning *plan,
                                            W1Reinforcements *supply);
enum W1TurnPhase w1_complete_computer_marches(W1TurnController *turn, W1ComputerContext *ai,
                                             const W1ComputerRules *rules, const W1PlayerRules *player,
                                             W1MarchState *march, const W1MarchRules *march_rules,
                                             W1Reinforcements *supply, const W1DemoOrderMemory *memory);
void queue_strong_unit(W1SavedGame *g, const W1ComputerContext *ai, int16_t city, int16_t dest,
                       int matching_class, uint32_t *rng);
/* Retail 29b2:0cd6 (dest -1: find a weaker assault city of the same class first) and 29b2:10f4. */
void supply_assault(W1SavedGame *g, W1ComputerContext *ai, W1CityPlanning *plan,
                    W1Reinforcements *supply, int16_t source, int16_t dest, uint32_t *rng);
void select_reinforcement_city(W1SavedGame *g, W1ComputerContext *ai, const W1CityStrategyRules *rules,
                               W1CityPlanning *plan, W1Reinforcements *supply, int16_t source, uint32_t *rng);
#endif
