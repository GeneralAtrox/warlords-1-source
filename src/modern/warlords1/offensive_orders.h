#ifndef WARLORDS1_OFFENSIVE_ORDERS_H
#define WARLORDS1_OFFENSIVE_ORDERS_H
#include "city_strategy.h"

typedef struct {
    int16_t priorities[W1_CITY_COUNT];
    /* For side seven, hostility[side][15] reads a word in runtime scratch.
     * The retail program initializes this word to zero with the other BSS. */
    int16_t last_side_neutral_hostility;
    /* Retail 24ef:0004 ends a change of war target with a timed map message (format 39e5:24c2, shown by
     * 29b2:0a6a); the frontier search reports the new target here when a presenter is set. */
    void (*announce_war)(void *context, int side, int rival);
    void *announce_context;
} W1OffensiveSearch;

int w1_measure_city_lead(const W1SavedGame *g, int16_t *leader);
int w1_choose_war_opponent(W1Edition edition, W1SavedGame *g, int16_t side, uint32_t *rng);
void w1_choose_assault_unit(W1SavedGame *g,const W1ComputerContext *ai,int16_t city,int16_t preference);
void w1_start_city_assault(W1SavedGame *g,W1ComputerContext *ai,W1CityPlanning *plan,int16_t city,int16_t enemy);
int w1_assign_flying_assault(W1SavedGame *g,W1ComputerContext *ai,W1CityPlanning *plan,uint32_t *rng);
int16_t w1_score_enemy_cities(const W1SavedGame *g,const W1ComputerContext *ai,W1OffensiveSearch *search,
                              int attacks_on_opponent,int other_side,uint32_t *rng);
int w1_find_frontier_assault(W1SavedGame *g,W1ComputerContext *ai,W1CityPlanning *plan,W1OffensiveSearch *search,
                             int16_t *source,int16_t *target,uint32_t *rng);
int w1_choose_flying_target(const W1SavedGame *g,const W1ComputerContext *ai,int16_t origin,int16_t *target,
                            uint32_t *rng);
void w1_launch_ready_assaults(W1SavedGame *g,W1ComputerContext *ai,W1CityPlanning *plan,uint32_t *rng);
#endif
