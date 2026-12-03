#ifndef WARLORDS1_CITY_STRATEGY_H
#define WARLORDS1_CITY_STRATEGY_H
#include "computer_strategy.h"

typedef struct {
    int16_t defense_price[11], fortify_threshold[11], corner_x[4], corner_y[4], priority_city[7];
} W1CityStrategyRules;

int w1_read_city_strategy_rules(FILE *file, W1CityStrategyRules *rules);
int16_t w1_raze_city(W1Edition edition, W1SavedGame *game, int16_t x, int16_t y);
/* Retail also sets reserve (2, 4, 6 or 12). The demo has no such argument. */
int16_t w1_plan_city_defense(W1Edition edition, W1SavedGame *game, int16_t side, int16_t city,
                             const int16_t links[W1_CITY_LINKS], const W1CityStrategyRules *rules,
                             uint32_t *rng, int16_t *garrison, int16_t *reserve);
int16_t w1_organize_city_garrison(W1Edition edition, W1SavedGame *game, W1ComputerContext *context,
                                 const W1CityStrategyRules *rules, int16_t city, int16_t *mode, uint32_t *rng);
/* First strategic city pass. The original invokes its multi-mode garrison
 * organizer with mode zero here. scratch_order belongs to the strategic caller. */
int16_t w1_plan_city_expansion(W1Edition edition, W1SavedGame *game, W1ComputerContext *context,
                               const W1CityStrategyRules *rules, int16_t city, int16_t *scratch_order,
                               uint32_t *rng);
typedef struct {
    int16_t orders[W1_CITY_COUNT], expansions, uncommitted, assaults, ground_assaults, seek_target;
} W1CityPlanning;
typedef struct {
    int16_t active_limit[4], minimum_gold[7], demo_outside_owner;
} W1OffensiveRules;

enum W1TurnPhase w1_plan_computer_expansion(W1TurnController *turn, W1ComputerContext *context,
                                           const W1ComputerRules *computer, const W1PlayerRules *player,
                                           const W1CityStrategyRules *rules, W1CityPlanning *plan);
int w1_read_offensive_rules(FILE *file, W1OffensiveRules *rules);
enum W1TurnPhase w1_review_city_orders(W1TurnController *turn, W1ComputerContext *context,
                                      const W1ComputerRules *computer, const W1CityStrategyRules *rules,
                                      const W1OffensiveRules *offensive, W1CityPlanning *plan);

#endif
