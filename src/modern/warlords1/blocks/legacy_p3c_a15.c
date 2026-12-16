#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_io.h"
#include "block_words.h"
#include "city_assault.h"
#include "offensive_orders.h"

/* Block-form wrappers (retail 2.10) over the live frontier assault search (24ef:1292) and the city expansion pass
   (27ed:061e), on the shared conversion in legacy_p3c_a14.c (every global by its DOS address). Both originals take
   the current side (ds:7ea6h) as their side; the live functions read it from the game. */

W1SavedGame *w1b_load_offense_p3c14(W1ComputerContext **ai, uint32_t **rng, W1CityPlanning **plan,
                                    W1OffensiveSearch **search);
void w1b_garrison_p3c14(W1Garrison *formation, W1ComputerContext *ai, int16_t city);
void w1b_store_offense_p3c14(const W1Garrison *formation);

/* 24ef:1292. Chooses the war target (announcing a new one), sends fliers, scores the enemy cities next to the
   cities free to attack and picks the farthest staging city (its number at `source`, the target at `target`). */
int16_t w1b_find_frontier_assault(int16_t side, uint8_t *source, uint8_t *target)
{
    W1ComputerContext *ai;
    uint32_t *rng;
    W1CityPlanning *plan;
    W1OffensiveSearch *search;
    W1SavedGame *g = w1b_load_offense_p3c14(&ai, &rng, &plan, &search);
    int16_t from = (int16_t)w1b_word(source, 0, 0), to = (int16_t)w1b_word(target, 0, 0), result;

    (void)side;
    result = (int16_t)w1_find_frontier_assault(g, ai, plan, search, &from, &to, rng);
    w1b_put(source, 0, 0, (uint16_t)from);
    w1b_put(target, 0, 0, (uint16_t)to);
    w1b_store_offense_p3c14(NULL);
    return result;
}

/* 27ed:061e. The first city pass for `city`: a soldier for an empty enemy city, the garrison (mode 0), and the
   free reserves to a preferred or the least sought neutral city; the order word of the city is ds:afbeh + 2 *
   city. */
int16_t w1b_plan_city_expansion(int16_t city)
{
    W1ComputerContext *ai;
    uint32_t *rng;
    W1CityPlanning *plan;
    W1Garrison formation;
    int16_t result;

    (void)w1b_load_offense_p3c14(&ai, &rng, &plan, NULL);
    w1b_garrison_p3c14(&formation, ai, city);
    result = w1_expand_from_city(W1C_GAME_EDITION, &formation, &plan->orders[city], rng);
    w1b_store_offense_p3c14(&formation);
    return result;
}
