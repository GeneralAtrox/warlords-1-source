#include <stdint.h>
#include <string.h>

#include "block_hooks.h"
#include "block_io.h"
#include "block_words.h"
#include "city_assault.h"
#include "offensive_orders.h"

/* Block-form wrappers (retail 2.10) over the live computer offensive orders (segment 24efh), and the conversion
   legacy_p3c_a15.c and legacy_p3c_a16.c share. It extends the computer conversion of legacy_p3c_a11.c
   (w1b_load_ai_p3c11: cities, armies, items, sites, map, rule tables, dice state, refreshed live context) with the
   offensive state, every global at its DOS address: city counts 20aeh, income 20ceh, alive words 2322h, hostility
   b804h (8 by 8 words; the search's last-side neutral word is b892h), the city planner's order words afbeh, the
   search priorities a13ah, the side name pointers 7each, and the city rules: corner offsets 3e28h/3e30h, corner
   counts 3e38h (the garrison's working counts, kept between calls as in the original), the preferred neutral
   cities 43f4h and the fortification prices at 306dh:0000h. */

W1SavedGame *w1b_load_ai_p3c11(W1ComputerContext **ai, uint32_t **rng);
void w1b_store_ai_p3c11(void);
int16_t w1b_word_p3c11(uint16_t offset);
void w1b_put_p3c11(uint16_t offset, int value);

W1C_CALLEE_HOOK(int16_t, w1c_sprintf_war_p3c14, (uint8_t *unused_buffer, uint16_t format, uint16_t first,
                                                 uint16_t second)) /* 39e5:24c2 */
W1C_CALLEE_HOOK(void, w1c_timed_message_p3c14, (uint8_t *unused_text, int16_t ticks)) /* 29b2:0a6a */

enum { PRICES_P3C14 = 0x306d };

static W1SavedGame *game_p3c14;
static W1CityPlanning plan_p3c14;
static W1OffensiveSearch search_p3c14;
static W1CityStrategyRules rules_p3c14;

static void words_in_p3c14(int16_t *words, uint16_t offset, int count)
{
    memcpy(words, w1_near_pointer(offset), sizeof *words * (size_t)count);
}

static void words_out_p3c14(uint16_t offset, const int16_t *words, int count)
{
    memcpy(w1_near_pointer(offset), words, sizeof *words * (size_t)count);
}

/* 24ef:0004's closing message: "<side> declares war on <rival>" formatted from the side name pointers and shown
   for 100 ticks. The original names the current side and its war target. */
static void announce_p3c14(void *context, int side, int rival)
{
    uint8_t line[80] = {0};
    uint16_t first = (uint16_t)w1b_word_p3c11((uint16_t)(0x7eac + 2 * side));
    uint16_t second = (uint16_t)w1b_word_p3c11((uint16_t)(0x7eac + 2 * rival));

    (void)context;
    (void)W1C_CALL(w1c_sprintf_war_p3c14)(line, 0x3e12, first, second);
    W1C_CALL(w1c_timed_message_p3c14)(line, 100);
}

/* The live game, computer context, city planning, offensive search and city rules over the DOS globals. */
W1SavedGame *w1b_load_offense_p3c14(W1ComputerContext **ai, uint32_t **rng, W1CityPlanning **plan,
                                    W1OffensiveSearch **search)
{
    W1SavedGame *g = w1b_load_ai_p3c11(ai, rng);

    words_in_p3c14(g->city_counts, 0x20ae, 8);
    words_in_p3c14(g->income, 0x20ce, 8);
    words_in_p3c14(g->alive, 0x2322, 8);
    words_in_p3c14(&g->diplomacy.hostility[0][0], 0xb804, 64);
    memset(&plan_p3c14, 0, sizeof plan_p3c14);
    words_in_p3c14(plan_p3c14.orders, 0xafbe, W1_CITY_COUNT);
    memset(&search_p3c14, 0, sizeof search_p3c14);
    words_in_p3c14(search_p3c14.priorities, 0xa13a, W1_CITY_COUNT);
    search_p3c14.last_side_neutral_hostility = w1b_word_p3c11(0xb892);
    search_p3c14.announce_war = announce_p3c14;
    memset(&rules_p3c14, 0, sizeof rules_p3c14);
    memcpy(rules_p3c14.defense_price, w1_dos_pointer(PRICES_P3C14, 0), sizeof rules_p3c14.defense_price);
    words_in_p3c14(rules_p3c14.corner_x, 0x3e28, 4);
    words_in_p3c14(rules_p3c14.corner_y, 0x3e30, 4);
    words_in_p3c14(rules_p3c14.priority_city, 0x43f4, 7);
    game_p3c14 = g;
    if (plan)
        *plan = &plan_p3c14;
    if (search)
        *search = &search_p3c14;
    return g;
}

/* A garrison working set for `city`, its corner counts the original's words at ds:3e38h. */
void w1b_garrison_p3c14(W1Garrison *formation, W1ComputerContext *ai, int16_t city)
{
    memset(formation, 0, sizeof *formation);
    formation->game = game_p3c14;
    formation->ai = ai;
    formation->rules = &rules_p3c14;
    formation->number = city;
    words_in_p3c14(formation->corners, 0x3e38, 4);
}

void w1b_store_offense_p3c14(const W1Garrison *formation)
{
    const W1SavedGame *g = game_p3c14;

    w1b_store_ai_p3c11();
    words_out_p3c14(0x20ae, g->city_counts, 8);
    words_out_p3c14(0x20ce, g->income, 8);
    words_out_p3c14(0x2322, g->alive, 8);
    words_out_p3c14(0xb804, &g->diplomacy.hostility[0][0], 64);
    words_out_p3c14(0xcc74, g->diplomacy.war_target, 8);
    words_out_p3c14(0xafbe, plan_p3c14.orders, W1_CITY_COUNT);
    words_out_p3c14(0xa13a, search_p3c14.priorities, W1_CITY_COUNT);
    if (formation)
        words_out_p3c14(0x3e38, formation->corners, 4);
}

/* 24ef:181e. A friendly city whose neighbours are all friendly or neutral sends fliers at a city of the war
   target (rolled among them); a standing friendly air assault cancels the search. */
int16_t w1b_assign_flying_assault(void)
{
    W1ComputerContext *ai;
    uint32_t *rng;
    W1CityPlanning *plan;
    W1SavedGame *g = w1b_load_offense_p3c14(&ai, &rng, &plan, NULL);
    int16_t result = (int16_t)w1_assign_flying_assault(g, ai, plan, rng);

    w1b_store_offense_p3c14(NULL);
    return result;
}

/* 24ef:1b68. The staging target (the word at `target`) of the assault forming in `city`: kept, or replaced by a
   closer, weaker neighbour; nonzero while the target is still worth attacking. */
int16_t w1b_reconsider_staging_target(uint8_t *target, int16_t city)
{
    W1ComputerContext *ai;
    uint32_t *rng;
    W1Garrison formation;
    int16_t staging = (int16_t)w1b_word(target, 0, 0), result;

    (void)w1b_load_offense_p3c14(&ai, &rng, NULL, NULL);
    w1b_garrison_p3c14(&formation, ai, city);
    result = w1_reconsider_staging_target(&formation, &staging);
    w1b_put(target, 0, 0, (uint16_t)staging);
    w1b_store_offense_p3c14(NULL);
    return result;
}

/* 24ef:0004. The war target of `side`; a new one is announced (the current side's name and its target's). */
int16_t w1b_choose_war_opponent(int16_t side)
{
    W1ComputerContext *ai;
    uint32_t *rng;
    W1SavedGame *g = w1b_load_offense_p3c14(&ai, &rng, NULL, NULL);
    int16_t result = (int16_t)w1_choose_war_opponent(W1_RETAIL_210, g, side, rng);
    int player = g->production.player;

    if (result)
        announce_p3c14(NULL, player, g->diplomacy.war_target[player]);
    w1b_store_offense_p3c14(NULL);
    return result;
}
