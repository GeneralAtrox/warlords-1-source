#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_hooks.h"
#include "block_io.h"
#include "block_words.h"
#include "computer/city_strategy.h"
#include "offensive_orders.h"
#include "savegame.h"

/* Block-form wrappers (lane 4B, retail 2.10) over the live computer-player city strategy. The 80 city records at
   ds:4632h are 100 bytes each and match W1ProductionCity byte for byte; the player records at ds:20deh are 20
   bytes (gold +2, aggressor +4, capital +6 and +8) and match W1SavedPlayer; the side is the word ds:7ea6h; the
   war targets are the eight words at ds:cc74h and the hostility rows the 8 by 8 words at ds:b804h. */

static W1SavedGame b5_game;
static W1ComputerContext b5_ai;

static void load_words_p3c5(int16_t *out, const uint8_t *words, int count)
{
    for (int i = 0; i < count; ++i) {
        out[i] = (int16_t)w1b_word(words, 0, (uint16_t)(2 * i));
    }
}

static void store_words_p3c5(uint8_t *words, const int16_t *in, int count)
{
    for (int i = 0; i < count; ++i) {
        w1b_put(words, 0, (uint16_t)(2 * i), (uint16_t)in[i]);
    }
}

/* 29b2:129e. The assault unit of city `city`: the best score 10 - strength + build days among the available
   non-naval units (only those of the movement class of unit `preference` unless it is -1; an island city with a
   target uses unit 9's class), then the strongest, then the cheapest. It becomes the city's preferred unit (+5eh);
   with none, an island city drops its target (+5ah = -1), any other city takes unit 2. `movement` is ds:4376h. */
void w1b_choose_assault_unit(int16_t city, int16_t preference, uint8_t *cities, const uint8_t *movement)
{
    memcpy(&b5_game.production.cities[city], cities + 100 * city, sizeof(W1ProductionCity));
    load_words_p3c5(b5_ai.movement, movement, 16);
    w1_choose_assault_unit(&b5_game, &b5_ai, city, preference);
    memcpy(cities + 100 * city, &b5_game.production.cities[city], sizeof(W1ProductionCity));
}

/* 29b2:0350. Garrison and reserve wanted in city `city` of the side (the two near words): 2 and 2 for a side with
   five gold or less, else 4 plus one per hostile linked city (links ds:3f8ah, six words a city) and a reserve of
   6, or 12 next to the war target. A city with no friendly and two warring neighbours, no target, of an aggressor
   side with more than six cities and more than 20 tiles from its capital is razed (original 3043:01d8 does it as
   the live w1_raze_city: income words ds:20ceh, counts ds:20aeh, the map behind ds:9398h, the hostility rows;
   a razed capital moves as 2289:1075 does). A side above difficulty 0 buys one defence level below 3 when its
   gold beats the price (word table at the segment ds:936ch) plus 200. */
int16_t w1b_plan_city_defense(int16_t city, uint8_t *garrison, uint8_t *reserve, uint8_t *cities,
                              const uint8_t *links, const uint8_t *side, uint8_t *players, uint8_t *counts,
                              const uint8_t *targets, const uint8_t *difficulty, const uint8_t *prices,
                              uint8_t *income, uint8_t *hostility, uint16_t *tiles)
{
    W1CityStrategyRules rules;
    int16_t place[W1_CITY_LINKS], quota = 0, spare = 0, result;
    int16_t who = (int16_t)w1b_word(side, 0, 0);
    uint32_t state = 0;

    memset(&rules, 0, sizeof rules);
    load_words_p3c5(rules.defense_price, prices, 11);
#ifdef W1C_DEMO_102
    (void)reserve;
    load_words_p3c5(rules.fortify_threshold, w1_near_pointer(0x38ac), 11);
    memcpy(&state, w1_near_pointer(0x8478), sizeof state);
#endif
    load_words_p3c5(place, links + 12 * city, W1_CITY_LINKS);
    memcpy(b5_game.production.cities, cities, sizeof b5_game.production.cities);
    memcpy(b5_game.player_records, players, sizeof b5_game.player_records);
    load_words_p3c5(b5_game.city_counts, counts, 8);
    load_words_p3c5(b5_game.income, income, 8);
    load_words_p3c5(b5_game.difficulty, difficulty, 8);
    load_words_p3c5(b5_game.diplomacy.war_target, targets, 8);
    load_words_p3c5(&b5_game.diplomacy.hostility[0][0], hostility, 64);
    b5_game.production.player = who;
    b5_game.production.tiles = tiles;
    result = w1_plan_city_defense(W1C_GAME_EDITION, &b5_game, who, city, place, &rules, &state, &quota, &spare);
    memcpy(cities, b5_game.production.cities, sizeof b5_game.production.cities);
    memcpy(players, b5_game.player_records, sizeof b5_game.player_records);
    store_words_p3c5(counts, b5_game.city_counts, 8);
    store_words_p3c5(income, b5_game.income, 8);
    store_words_p3c5(hostility, &b5_game.diplomacy.hostility[0][0], 64);
    w1b_put(garrison, 0, 0, (uint16_t)quota);
#ifdef W1C_DEMO_102
    memcpy(w1_near_pointer(0x8478), &state, sizeof state);
#else
    w1b_put(reserve, 0, 0, (uint16_t)spare);
#endif
    return result;
}

/* The truce caption: the original's sprintf (39e5:24c2) into the caller's 35-byte buffer and the message routine
   29b2:0a6a (text, wait), pinned in the spec. */
W1C_CALLEE_HOOK(int16_t, w1c_sprintf_truce_p3c5, (uint8_t *text, uint16_t format, uint16_t first, uint16_t second))
W1C_CALLEE_HOOK(void, w1c_show_truce_p3c5, (const uint8_t *text, int16_t wait))

/* 29b2:05a8. A 1d4 roll of 0 (dice ds:8fa2h) lets a hard (difficulty words ds:7e96h) side and its hard, non-human
   (ds:7e86h) war target that targets it back sign a truce, once a game per side (player word +12h), when both hold
   ten or more cities (ds:20aeh) within five of each other and the living (ds:2322h) leader is at least five ahead
   of both: the hostility between them clears and towards the leader grows by 10, city claims (+52h) and targets
   (+5ah, the vector of a city whose target goes) between them and the army orders (segment ds:936eh, count
   ds:acc8h, +14h falls back to +16h) are dropped, both war targets become -1 and the caption "%s signs a truce with
   %s" (names through the pointer words ds:7each) is shown. The original's AX is the message routine's leftover,
   which its caller 27ed:0006 ignores. */
void w1b_consider_ai_truce(const uint8_t *side, uint8_t *targets, const uint8_t *alive, const uint8_t *counts,
                           const uint8_t *difficulty, const uint8_t *human, uint8_t *players, uint8_t *hostility,
                           uint8_t *cities, const uint8_t *count, uint8_t *armies, uint8_t *rng,
                           const uint8_t *labels)
{
    static W1ComputerRules rules;
    int16_t who = (int16_t)w1b_word(side, 0, 0);
    uint16_t rival = w1b_word(targets, 0, (uint16_t)(2 * who));
    uint32_t state = (uint32_t)w1b_word(rng, 0, 0) | (uint32_t)w1b_word(rng, 0, 2) << 16;

    memcpy(b5_game.production.cities, cities, sizeof b5_game.production.cities);
    memcpy(b5_game.player_records, players, sizeof b5_game.player_records);
    load_words_p3c5(b5_game.diplomacy.war_target, targets, 8);
    load_words_p3c5(b5_game.alive, alive, 8);
    load_words_p3c5(b5_game.city_counts, counts, 8);
    load_words_p3c5(b5_game.difficulty, difficulty, 8);
    load_words_p3c5(b5_game.diplomacy.human, human, 8);
    load_words_p3c5(&b5_game.diplomacy.hostility[0][0], hostility, 64);
    b5_game.production.player = who;
    b5_game.production.armies = (W1Army *)(void *)armies;
    b5_game.production.high_water = (int16_t)w1b_word(count, 0, 0);
#ifdef W1C_DEMO_102
    load_words_p3c5(b5_game.production.upkeep, w1_near_pointer(0x17ba), 8);
    load_words_p3c5(rules.peace_hostility, w1_near_pointer(0x38dc), 9);
#endif
    if (w1_consider_ai_truce(W1C_GAME_EDITION, &b5_game, &rules, NULL, &state) > 0) {
        uint8_t text[35];

        (void)W1C_CALL(w1c_sprintf_truce_p3c5)(text, W1C_ADDR(0x441e, 0x38c2), w1b_word(labels, 0, (uint16_t)(2 * who)),
                                               w1b_word(labels, 0, (uint16_t)(2 * rival)));
        W1C_CALL(w1c_show_truce_p3c5)(text, 100);
    }
    memcpy(cities, b5_game.production.cities, sizeof b5_game.production.cities);
    memcpy(players, b5_game.player_records, sizeof b5_game.player_records);
#ifdef W1C_DEMO_102
    store_words_p3c5(w1_near_pointer(0x17ba), b5_game.production.upkeep, 8);
#endif
    store_words_p3c5(targets, b5_game.diplomacy.war_target, 8);
    store_words_p3c5(hostility, &b5_game.diplomacy.hostility[0][0], 64);
    w1b_put(rng, 0, 0, (uint16_t)state);
    w1b_put(rng, 0, 2, (uint16_t)(state >> 16));
}
