#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_io.h"
#include "block_words.h"
#include "battlefield.h"
#include "cities.h"
#include "computer/computer_strategy.h"
#include "offensive_orders.h"
#include "savegame.h"
#include "warlords1.h"

/* Block-form wrappers (legacy list 2e, retail 2.10) over the rebuilt modern war-planning helpers. The 80 city
   records at ds:4632h are 100 bytes each and match W1ProductionCity byte for byte (x, y, owner at +19h, the
   conquest word at +52h); the army records (24 bytes) match W1Army; the six-word link rows start at ds:3f8ah. */

static W1SavedGame plan_game;
static W1ComputerContext plan_context;
static W1OffensiveSearch plan_search;

/* 24ef:032e. Finds the side with the most cities (counts at ds:20aeh, ties to the lowest side) and writes it
   through `leader`; returns its lead over the runner-up, less five (nothing less than zero) unless the strongest
   side is a human at maximum difficulty (difficulty words ds:7e96h, human words ds:7e86h, side word ds:7ea6h). */
int16_t w1b_measure_city_lead(uint8_t *leader, const uint8_t *counts, const uint8_t *difficulty,
                              const uint8_t *human, const uint8_t *side)
{
    int16_t found = -1;
    int lead;

    for (int i = 0; i < 8; ++i) {
        plan_game.city_counts[i] = (int16_t)w1b_word(counts, 0, (uint16_t)(2 * i));
        plan_game.difficulty[i] = (int16_t)w1b_word(difficulty, 0, (uint16_t)(2 * i));
        plan_game.diplomacy.human[i] = (int16_t)w1b_word(human, 0, (uint16_t)(2 * i));
    }
    plan_game.production.player = (int8_t)w1b_word(side, 0, 0);
    lead = w1_measure_city_lead(&plan_game, &found);
    w1b_put(leader, 0, 0, (uint16_t)found);
    return (int16_t)lead;
}

/* 24ef:1198. Danger to city `number` from the first `count` army records (ds:acc8h): 2 once the turn (ds:b6d4h)
   is past 15 or when a foreign army within 20 tiles is a human's or is heading for the city, 1 for any other
   foreign army within 20 tiles, else 0. The army owner is the byte at +5; the destination city is the word at +14h. */
int16_t w1b_assess_city_threat(int16_t number, const uint8_t *cities, const uint8_t *turn, const uint8_t *side,
                               const uint8_t *human, const uint8_t *count, const uint8_t *armies)
{
    W1City city;
    int16_t humans[8];

    for (int i = 0; i < 8; ++i) {
        humans[i] = (int16_t)w1b_word(human, 0, (uint16_t)(2 * i));
    }
    city.x = (int16_t)w1b_word(cities, 0, (uint16_t)(100 * number));
    city.y = (int16_t)w1b_word(cities, 0, (uint16_t)(100 * number + 2));
    city.owner = 0;
    return w1_assess_city_threat(&city, number, (int16_t)w1b_word(turn, 0, 0), (uint8_t)w1b_word(side, 0, 0), humans,
                                 (const W1Army *)(uintptr_t)armies, (int16_t)w1b_word(count, 0, 0));
}

/* 2289:1075. After a side loses its capital: the side's own city with the highest number becomes its capital
   (capital words at ds:20deh + 20 * side + 6 and + 8). Returns 0 for a side without cities or one without a city
   record, else 1. */
uint16_t w1b_relocate_captured_capital(int16_t side, const uint8_t *counts, uint8_t *players, const uint8_t *cities)
{
    uint16_t result;

    for (int i = 0; i < 8; ++i) {
        plan_game.city_counts[i] = (int16_t)w1b_word(counts, 0, (uint16_t)(2 * i));
    }
    memcpy(plan_game.player_records, players, sizeof plan_game.player_records);
    memcpy(plan_game.production.cities, cities, sizeof plan_game.production.cities);
    result = (uint16_t)w1_relocate_captured_capital(&plan_game, side);
    memcpy(players, plan_game.player_records, sizeof plan_game.player_records);
    return result;
}

/* 24ef:164c. Scores every city that has no priority yet (the 80 words at ds:a13ah), none of them neutral (owner
   15), with the dice (generator state ds:8fa2h): the rival's cities (war target of the side, word table ds:cc74h)
   60 more, ones claimed by the side or by `other_side` 40, ones the side is hostile to (hostility rows at ds:b804h,
   16 bytes a side) 20 more unless `attacks_on_opponent`, plus each neighbour (link rows ds:3f8ah) 10, 7 or 5.
   The best score above 25 gives the target city, else -1. */
int16_t w1b_score_enemy_cities(int16_t attacks_on_opponent, int16_t other_side, uint8_t *priorities,
                               const uint8_t *cities, const uint8_t *side, const uint8_t *targets,
                               const uint8_t *hostility, const uint8_t *links, uint8_t *rng)
{
    uint32_t state = (uint32_t)w1b_word(rng, 0, 0) | ((uint32_t)w1b_word(rng, 0, 2) << 16);
    int16_t result;

    memset(&plan_search, 0, sizeof plan_search);
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        plan_search.priorities[i] = (int16_t)w1b_word(priorities, 0, (uint16_t)(2 * i));
    }
    plan_search.last_side_neutral_hostility = (int16_t)w1b_word(hostility, 0, 142);
    memcpy(plan_game.production.cities, cities, sizeof plan_game.production.cities);
    plan_game.production.player = (int8_t)w1b_word(side, 0, 0);
    for (int i = 0; i < 8; ++i) {
        plan_game.diplomacy.war_target[i] = (int16_t)w1b_word(targets, 0, (uint16_t)(2 * i));
        for (int j = 0; j < 8; ++j) {
            plan_game.diplomacy.hostility[i][j] = (int16_t)w1b_word(hostility, 0, (uint16_t)(16 * i + 2 * j));
        }
    }
    plan_context.ai.city_links = (const int16_t (*)[W1_CITY_LINKS])(const void *)links;
    result = w1_score_enemy_cities(&plan_game, &plan_context, &plan_search, attacks_on_opponent, other_side, &state);
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        w1b_put(priorities, 0, (uint16_t)(2 * i), (uint16_t)plan_search.priorities[i]);
    }
    w1b_put(rng, 0, 0, (uint16_t)state);
    w1b_put(rng, 0, 2, (uint16_t)(state >> 16));
    return result;
}

/* 2289:139e. A hero (far pointer: the army record at `offset` in segment 38f4h as emulated (48f4h in the listing); its serial word at +0ah) falls: its
   active flag (bytes at ds:65beh) clears, the hero count (word ds:b8c4h) drops by one, the carried items (the object
   list the original builds with 2e03:0000: count ds:a86ah, ids ds:a97ah, name pointers ds:ae34h) fall to the
   ground at (x, y). The hero need not be among the first `count` armies (word ds:acc8h); it then owns no item. */
uint16_t w1b_drop_fallen_hero_items(uint16_t offset, uint16_t segment, int16_t x, int16_t y, uint8_t *active,
                                    uint8_t *heroes, const uint8_t *count, const uint8_t *armies, uint8_t *items,
                                    uint8_t *list_count, uint8_t *ids, uint8_t *names)
{
    static W1Inventory world;
    const W1Army *pool = (const W1Army *)(const void *)armies;
    const W1Army *hero = segment == W1C_ARMY_SEG && offset % 24u == 0 && offset / 24u < 8u ? &pool[offset / 24u] : NULL;
    uint16_t result;

    if (hero == NULL) {
        return 0;
    }
    memcpy(world.items, items, sizeof world.items);
    memcpy(world.hero_active, active, sizeof world.hero_active);
    world.hero_count = (int16_t)w1b_word(heroes, 0, 0);
    result = (uint16_t)w1_drop_fallen_hero_items(&world, pool, (int16_t)w1b_word(count, 0, 0), hero, x, y);
    memcpy(items, world.items, sizeof world.items);
    memcpy(active, world.hero_active, sizeof world.hero_active);
    w1b_put(heroes, 0, 0, (uint16_t)world.hero_count);
    w1b_put(list_count, 0, 0, (uint16_t)world.list.count);
    for (int i = 0; i < world.list.count; ++i) {
        const char *name = world.list.names[i];

        w1b_put(ids, 0, (uint16_t)(2 * i), (uint16_t)world.list.ids[i]);
        w1b_put(names, 0, (uint16_t)(2 * i),
                (uint16_t)(W1C_ADDR(0x217e, 0x187a) + (uint16_t)(name - (const char *)world.items)));
    }
    return result;
}
