#ifndef WARLORDS1_RETAIL_HERO_ORDERS_H
#define WARLORDS1_RETAIL_HERO_ORDERS_H
#include "computer_strategy.h"

typedef struct {
    int16_t chance[8][4], destination[8][4];
} W1FirstTurnOrders;

typedef struct {
    int16_t active, remaining, picked_up, heroes, current_city;
} W1RetailHeroPhase;

void w1_begin_retail_hero_orders(W1SavedGame *game, W1ComputerContext *ai, uint32_t *rng);
void w1_order_flying_escorts(const W1StrategyMap *map, int16_t side, int16_t slot, int16_t destination);
int w1_rally_hero_escort(W1SavedGame *game, W1ComputerContext *ai, int16_t slot,
                         int16_t city, int16_t heroes, uint32_t *rng);
void w1_support_city_assault(W1SavedGame *game, W1ComputerContext *ai, int16_t slot, int16_t city,
                            int special, int16_t heroes, uint32_t *rng);
int w1_plan_retail_hero_order(W1SavedGame *game, W1ComputerContext *ai, int16_t slot, int16_t city,
                              int16_t heroes, uint32_t *rng);
int w1_plan_retail_special_army(W1SavedGame *game, W1ComputerContext *ai, int16_t slot, int16_t city,
                                int16_t heroes, uint32_t *rng);
/* DOS returns 0 on its first-turn table order and 1 on scanning every slot.
 * -1 waits for the first-turn table or DOS segment. Resume with the same phase. */
int w1_plan_retail_special_orders(W1SavedGame *game, W1ComputerContext *ai, W1RetailHeroPhase *phase,
                                 const W1FirstTurnOrders *opening, const W1DemoOrderMemory *memory, uint32_t *rng);
#endif
