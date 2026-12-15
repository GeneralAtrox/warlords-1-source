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
/* w1_organize_city_garrison and w1_plan_city_expansion on a caller's working set (game, context, rules and city
 * set); its corner counts are the original's DGROUP words, kept from the last garrison that reached them. */
int16_t w1_arrange_city_garrison(W1Edition edition, W1Garrison *garrison, int16_t *mode, uint32_t *rng);
int16_t w1_expand_from_city(W1Edition edition, W1Garrison *garrison, int16_t *scratch_order, uint32_t *rng);
#endif
