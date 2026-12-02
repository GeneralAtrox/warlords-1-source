#ifndef WARLORDS1_PLAYER_SEARCH_H
#define WARLORDS1_PLAYER_SEARCH_H

#include "player_orders.h"

typedef enum {
    W1_SEARCH_NO_ARMY, W1_SEARCH_EXHAUSTED, W1_SEARCH_GROUND,
    W1_SEARCH_TEMPLE, W1_SEARCH_HERO_ENCOUNTER
} W1SearchResult;

/* site is the index in the scenario's 40-entry table. newly_blessed counts
 * newly set blessing flags, including units already at maximum strength. */
typedef struct {
    int16_t site, newly_blessed;
} W1PlayerSearch;

void w1_spend_search_movement(W1Selection *selection, W1Army *hero, int16_t cost);
int16_t w1_bless_selected_armies(W1Selection *selection, int16_t site);
W1SearchResult w1_search_player_tile(W1PlayerOrders *orders, W1PlayerSearch *result);

#endif
