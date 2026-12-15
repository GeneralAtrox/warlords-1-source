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
typedef struct {
    char intro[2][48], messages[6][48], sayings[12][64], regions[8][24], guardians[10][16];
    char following_site_name[20], following_guardian[16];
} W1LibraryText;

/* Returns 1 when loaded, 0 when absent and -1 for a malformed extension. */
int w1_read_library_text(FILE *file, W1LibraryText *text);
/* Returns whether the original waited for the player after displaying the clue. */
int w1_search_library(W1PlayerOrders *orders, const W1LibraryText *text, char message[96]);
/* The same; clue[0] is the d3 category (1 saying, 2 item, 3 site) and clue[1] the saying, item or site rolled. */
int w1_search_library_clue(W1PlayerOrders *orders, const W1LibraryText *text, char message[96], int16_t clue[2]);
int16_t w1_bless_selected_armies(W1Selection *selection, int16_t site);
W1SearchResult w1_search_player_tile(W1PlayerOrders *orders, W1PlayerSearch *result);

#endif
