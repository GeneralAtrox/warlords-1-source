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
#endif
