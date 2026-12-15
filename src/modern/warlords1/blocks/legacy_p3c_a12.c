#include <stdint.h>
#include <string.h>

#include "block_io.h"
#include "computer_strategy.h"
#include "retail_hero_orders.h"

/* Block-form wrappers (retail 2.10) over the live hero order planner and the special-army sweep, on the shared
   conversion in legacy_p3c_a11.c (every global by its DOS address). The sweep also reads the first-turn tables
   (chance ds:3ac8h, destination ds:3b08h: 8 sides by 4 words, the destination one-based) and keeps its hero count
   in ds:a056h and the current city in ds:a058h. */

W1SavedGame *w1b_load_ai_p3c11(W1ComputerContext **ai, uint32_t **rng);
void w1b_store_ai_p3c11(void);
int16_t w1b_word_p3c11(uint16_t offset);
void w1b_put_p3c11(uint16_t offset, int value);

/* 1d88:03a9. The hero in `slot`; the current city is ds:a058h, the hero count ds:a056h. */
int16_t w1b_plan_retail_hero_order(int16_t slot)
{
    W1ComputerContext *ai;
    uint32_t *rng;
    W1SavedGame *g = w1b_load_ai_p3c11(&ai, &rng);
    int16_t result = (int16_t)w1_plan_retail_hero_order(g, ai, slot, w1b_word_p3c11(0xa058),
                                                        w1b_word_p3c11(0xa056), rng);

    w1b_store_ai_p3c11();
    return result;
}

/* 1d88:000c. The whole sweep in one call, as the computer turn makes it: a fresh phase that starts from the DOS
   current city and the first-turn tables. The spec's orders stay inside the city, site and item tables, so no
   DOS view is needed for an order outside them (the live planner would answer -1 and wait for one). */
int16_t w1b_plan_retail_special_orders(void)
{
    static W1FirstTurnOrders opening;
    W1ComputerContext *ai;
    uint32_t *rng;
    W1SavedGame *g = w1b_load_ai_p3c11(&ai, &rng);
    W1RetailHeroPhase phase;
    int16_t result;

    memcpy(opening.chance, w1_near_pointer(0x3ac8), sizeof opening.chance);
    memcpy(opening.destination, w1_near_pointer(0x3b08), sizeof opening.destination);
    memset(&phase, 0, sizeof phase);
    phase.current_city = w1b_word_p3c11(0xa058);
    result = (int16_t)w1_plan_retail_special_orders(g, ai, &phase, &opening, NULL, rng);
    w1b_store_ai_p3c11();
    w1b_put_p3c11(0xa056, phase.heroes);
    w1b_put_p3c11(0xa058, phase.current_city);
    return result;
}
