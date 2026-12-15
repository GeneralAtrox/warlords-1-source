#ifndef WARLORDS1_RUIN_ENCOUNTER_H
#define WARLORDS1_RUIN_ENCOUNTER_H

#include "player_orders.h"

enum W1RuinOutcome {
    W1_RUIN_UNAVAILABLE, W1_RUIN_EMPTY, W1_RUIN_HERO_SLAIN, W1_RUIN_ARTIFACT,
    W1_RUIN_GOLD, W1_RUIN_ALLIES, W1_RUIN_ALTAR, W1_RUIN_THRONE,
    W1_RUIN_LEFT, W1_RUIN_STRENGTH
};

typedef struct {
    enum W1RuinOutcome outcome;
    int16_t site, guardian, amount;
} W1RuinEncounter;

/* Start after W1_SEARCH_HERO_ENCOUNTER. An altar or throne keeps the
 * selection until its decision is answered. amount holds the item slot,
 * gold, number of allies placed, or resulting change in strength. */
enum W1RuinOutcome w1_enter_hero_ruin(W1PlayerOrders *orders, int16_t site,
                                     const int16_t guardian_strengths[12],
                                     const W1Army ally_templates[6], W1RuinEncounter *encounter);
enum W1RuinOutcome w1_answer_hero_ruin(W1PlayerOrders *orders,W1RuinEncounter *encounter,int accept);
/* The altar and throne answers on orders->hero: the change in strength (0 when none). */
int16_t w1_pray_at_altar(W1PlayerOrders *orders);
int16_t w1_sit_on_throne(W1PlayerOrders *orders);

#endif
