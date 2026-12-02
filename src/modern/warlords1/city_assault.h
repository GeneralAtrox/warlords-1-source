#ifndef WARLORDS1_CITY_ASSAULT_H
#define WARLORDS1_CITY_ASSAULT_H
#include "city_strategy.h"

/* Temporary working set for the original multi-mode city organizer. */
typedef struct {
    W1SavedGame *game;
    W1ComputerContext *ai;
    const W1CityStrategyRules *rules;
    int16_t number, troops[32], corners[4], count, quota, mode;
} W1Garrison;

int16_t w1_reconsider_staging_target(W1Garrison *garrison, int16_t *target);
void w1_post_garrison_army(W1Garrison *garrison, int corner, int16_t slot);
void w1_form_city_assault(W1Edition edition, W1Garrison *garrison, int has_hero, uint32_t *rng);
#endif
