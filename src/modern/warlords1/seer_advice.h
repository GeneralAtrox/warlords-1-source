#ifndef WARLORDS1_SEER_ADVICE_H
#define WARLORDS1_SEER_ADVICE_H

#include "player_orders.h"

typedef enum {
    W1_ADVICE_CLOSED, W1_ADVICE_ITEMS, W1_ADVICE_SITES, W1_ADVICE_QUESTION
} W1AdviceMode;

typedef struct {
    W1AdviceMode mode;
    int16_t row, gift;
    int16_t site, item, guardian, contents, location, city, side;
} W1SeerAdvice;

/* Called after the human Search entry identifies a hero at a type-2 site. */
int w1_visit_seer(W1PlayerOrders *orders, W1SeerAdvice *advice, int16_t site);
int w1_list_advice_items(W1PlayerOrders *orders, W1SeerAdvice *advice);
int w1_list_advice_sites(W1PlayerOrders *orders, W1SeerAdvice *advice);
int w1_choose_advice(W1PlayerOrders *orders, W1SeerAdvice *advice);
/* The two answers w1_choose_advice gives (307e:0fa2, 307e:10c8): they fill advice from site or item `id` and
 * expect its item, site, city and side fields at -1. */
void w1_reveal_site(W1SavedGame *game, W1SeerAdvice *advice, int16_t id);
void w1_locate_magic_item(W1SavedGame *game, W1SeerAdvice *advice, int16_t id);
#endif
