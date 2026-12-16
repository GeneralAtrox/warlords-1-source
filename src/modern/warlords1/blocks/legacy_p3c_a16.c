#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_io.h"
#include "block_words.h"
#include "city_assault.h"
#include "offensive_orders.h"

/* Block-form wrapper (retail 2.10) over the live city garrison organizer (24ef:040e), on the shared conversion in
   legacy_p3c_a14.c (every global by its DOS address). The original takes the current side (ds:7ea6h) as its side;
   the live organizer reads it from the game. Its corner counts are the DGROUP words at ds:3e38h. */

W1SavedGame *w1b_load_offense_p3c14(W1ComputerContext **ai, uint32_t **rng, W1CityPlanning **plan,
                                    W1OffensiveSearch **search);
void w1b_garrison_p3c14(W1Garrison *formation, W1ComputerContext *ai, int16_t city);
void w1b_store_offense_p3c14(const W1Garrison *formation);

/* 24ef:040e. Gathers the side's armies in `city`, ranks them, and posts, sends or releases them by the mode word
   at `mode` (0 expansion, 3 defence, 4 vector support, 5 assault forming; 1, 2 and 6 come out). */
int16_t w1b_organize_city_garrison(int16_t side, int16_t city, uint8_t *mode)
{
    W1ComputerContext *ai;
    uint32_t *rng;
    W1Garrison formation;
    int16_t order = (int16_t)w1b_word(mode, 0, 0), result;

    (void)side;
    (void)w1b_load_offense_p3c14(&ai, &rng, NULL, NULL);
    w1b_garrison_p3c14(&formation, ai, city);
    result = w1_arrange_city_garrison(W1C_GAME_EDITION, &formation, &order, rng);
    w1b_put(mode, 0, 0, (uint16_t)order);
    w1b_store_offense_p3c14(&formation);
    return result;
}
