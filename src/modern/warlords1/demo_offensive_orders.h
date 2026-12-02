#ifndef WARLORDS1_DEMO_OFFENSIVE_ORDERS_H
#define WARLORDS1_DEMO_OFFENSIVE_ORDERS_H
#include "offensive_orders.h"

int w1_vector_demo_assault_units(W1SavedGame *game,W1ComputerContext *ai,W1CityPlanning *plan,
                                 int16_t origin,int enhanced);
int w1_reinforce_demo_assaults(W1SavedGame *game,W1ComputerContext *ai,W1CityPlanning *plan,int enhanced);
int w1_start_demo_assault(W1SavedGame *game,W1ComputerContext *ai,W1CityPlanning *plan,int16_t source,
                          int16_t target,int enhanced,uint32_t *rng);
int w1_find_demo_frontier_assault(W1SavedGame *game,W1ComputerContext *ai,W1CityPlanning *plan,
                                  const W1OffensiveSearch *search,int16_t *source,int16_t *target,
                                  int choose_opponent,int enhanced,uint32_t *rng);
int w1_redirect_demo_assault(const W1SavedGame *game,const W1ComputerContext *ai,int16_t *target,uint32_t *rng);
int w1_launch_demo_assaults(W1SavedGame *game,W1ComputerContext *ai,const W1CityPlanning *plan,uint32_t *rng);
#endif
