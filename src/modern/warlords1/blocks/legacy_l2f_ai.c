#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "army.h"
#include "battlefield.h"
#include "block_io.h"
#include "block_words.h"
#include "cities.h"
#include "gameplay.h"
#include "production.h"
#include "savegame.h"
#include "warlords1.h"

/* Block-form wrappers (legacy list 2f, retail 2.10) over the rebuilt modern computer-player city helpers. The 80
   city records at ds:4632h are 100 bytes each and match W1ProductionCity byte for byte; the army records (24 bytes)
   match W1Army; the map words start at offset 42h of the tile segment, 109 words a row. */

static W1Production f_world;
static W1SavedGame f_game;

/* 29b2:01b4. Reads city `city`'s current production: type, turns remaining, whether it has a vector and the
   target city (the city itself without a vector, else the city standing at the vector's tile). Returns 1 when
   the city is building something. The four results are words written through near pointers. */
uint16_t w1b_get_city_production(int16_t city, int16_t *type, int16_t *remaining, int16_t *vector,
                                 int16_t *destination, const uint8_t *cities)
{
    memcpy(f_world.cities, cities, sizeof f_world.cities);
    return (uint16_t)w1_get_city_production(&f_world, city, type, remaining, vector, destination);
}

/* 29b2:0278. Starts the computer player's production of `type` in `city` (vector to city `target` when `vector`),
   unless the side's gold (word ds:20e0h + 20 * side) is below the cost plus 30 after turn 5 (word ds:b6d4h). The
   build time is halved for a side whose word at ds:209eh is set. Returns 1 when production started. */
uint16_t w1b_set_ai_production_order(int16_t city, int16_t vector, int16_t target, int16_t type,
#ifdef W1C_DEMO_102
                                     int16_t preference, /* 1fb6:47ac selects one of three city defaults for type -1. */
#endif
                                     uint8_t *cities,
                                     const uint8_t *side, uint8_t *players, const uint8_t *turn,
                                     const uint8_t *enhance)
{
    int16_t index = (int16_t)w1b_word(side, 0, 0);
    uint8_t *gold_cell = players + 20 * index;
    int16_t gold = (int16_t)w1b_word(gold_cell, 0, 0);
    int16_t started;

    memcpy(f_world.cities, cities, sizeof f_world.cities);
    started = w1_set_ai_production_order(W1C_GAME_EDITION, &f_world, city, W1C_ADDR(0, preference), type, vector != 0, target,
                                         (int16_t)w1b_word(turn, 0, 0),
                                         w1b_word(enhance, 0, (uint16_t)(W1C_GAME_EDITION == W1_DEMO_102 ? 0 : 2 * index)) != 0, &gold);
    memcpy(cities, f_world.cities, sizeof f_world.cities);
    w1b_put(gold_cell, 0, 0, (uint16_t)gold);
    return (uint16_t)started;
}

/* 274c:0274. Clears the occupied flag (0800h) of every map word, then sets it on the tile of each of the first
   `count` army records (word ds:acc8h) that has an owner and a position. `tiles` starts at the map words. */
uint16_t w1b_rebuild_army_occupancy(const uint8_t *count, uint16_t *tiles, const uint8_t *armies)
{
    return (uint16_t)w1_rebuild_army_occupancy(tiles, (const W1Army *)(uintptr_t)armies,
                                               (int16_t)w1b_word(count, 0, 0));
}

/* 274c:0088. Gives every computer-controlled side (word ds:7e86h + 2 * side clear) a row of eight random hostility
   values at ds:b804h + 16 * side (-1000 towards itself) plus a boost for its preferred enemy chosen from the
   tables at ds:3f42h and ds:3f52h, and clears every side's war target (words at ds:cc74h). `rng` is the dice state
   at ds:8fa2h. Returns 1. */
uint16_t w1b_initialize_ai_hostility(const uint8_t *human, const uint8_t *enemies, uint8_t *hostility,
                                     uint8_t *war, uint8_t *rng)
{
    W1Diplomacy relations;
    uint32_t state = (uint32_t)w1b_word(rng, 0, 0) | ((uint32_t)w1b_word(rng, 0, 2) << 16);

    memset(&relations, 0, sizeof relations);
    for (int side = 0; side < 8; ++side) {
        relations.human[side] = (int16_t)w1b_word(human, 0, (uint16_t)(2 * side));
        relations.preferred_enemy[0][side] = (int16_t)w1b_word(enemies, 0, (uint16_t)(2 * side));
        relations.preferred_enemy[1][side] = (int16_t)w1b_word(enemies, 0, (uint16_t)(16 + 2 * side));
        for (int rival = 0; rival < 8; ++rival) {
            relations.hostility[side][rival] = (int16_t)w1b_word(hostility, 0, (uint16_t)(16 * side + 2 * rival));
        }
    }
    w1_initialize_ai_hostility(W1C_GAME_EDITION, &relations, &state);
    for (int side = 0; side < 8; ++side) {
        for (int rival = 0; rival < 8; ++rival) {
            w1b_put(hostility, 0, (uint16_t)(16 * side + 2 * rival), (uint16_t)relations.hostility[side][rival]);
        }
        w1b_put(war, 0, (uint16_t)(2 * side), (uint16_t)relations.war_target[side]);
    }
    w1b_put(rng, 0, 0, (uint16_t)state);
    w1b_put(rng, 0, 2, (uint16_t)(state >> 16));
    return 1;
}

/* 24ef:1a46. `position` points at the (x, y) words of a city; the highest-numbered city standing there is the
   one examined. For a computer side (ds:7e86h + 2 * side clear) at difficulty 3 (ds:7e96h + 2 * side) whose city
   has no word 15 at +54h, the 80 priority words at ds:a13ah become -1 and then 0 for each linked city (links at
   ds:3f8ah, six words a city, each link one more than the city) not owned by the side and not neutral. */
void w1b_update_conquest_priorities(const uint8_t *position, const uint8_t *cities, const uint8_t *links,
                                    const uint8_t *side, const uint8_t *human, const uint8_t *level,
                                    uint8_t *priorities)
{
    static int16_t link_words[W1_CITY_COUNT][W1_CITY_LINKS];
    int16_t slots[W1_CITY_COUNT];
    W1BattleState war;
    W1BattleRules rules;
    int index = (int16_t)w1b_word(side, 0, 0);
    int found = -1;

    memcpy(f_world.cities, cities, sizeof f_world.cities);
    for (int i = W1_CITY_COUNT - 1; i >= 0 && found < 0; --i) {
        if (f_world.cities[i].x == (int16_t)w1b_word(position, 0, 0) &&
            f_world.cities[i].y == (int16_t)w1b_word(position, 0, 2)) {
            found = i;
        }
    }
    if (found < 0) {
        return;
    }
    memset(&rules, 0, sizeof rules);
    memset(&war, 0, sizeof war);
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        slots[i] = (int16_t)w1b_word(priorities, 0, (uint16_t)(2 * i));
        for (int k = 0; k < W1_CITY_LINKS; ++k) {
            link_words[i][k] = (int16_t)w1b_word(links, 0, (uint16_t)(12 * i + 2 * k));
        }
    }
    f_game.production = f_world;
    f_game.production.player = (int16_t)index;
    f_game.diplomacy.human[index] = (int16_t)w1b_word(human, 0, (uint16_t)(W1C_GAME_EDITION == W1_DEMO_102 ? 0 : 2 * index));
    f_game.difficulty[index] = (int16_t)w1b_word(level, 0, (uint16_t)(W1C_GAME_EDITION == W1_DEMO_102 ? 0 : 2 * index));
    rules.city_links = link_words;
    war.game = &f_game;
    war.rules = &rules;
    war.retail_city_priorities = slots;
    w1_update_conquest_priorities(&war, (int16_t)found);
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        w1b_put(priorities, 0, (uint16_t)(2 * i), (uint16_t)slots[i]);
    }
}

/* 29b2:0068. Lists city `city`'s linked cities that still stand (terrain class 10 under the city, class table
   at ds:3934h): the neutral ones (owner 15) go into `neutral` with their count; an enemy one (not the side's, ds:7ea6h)
   whose four tiles are all unoccupied (flag 0800h) is returned (the last such city, -1 for none). */
int16_t w1b_find_city_expansion_targets(int16_t city, uint8_t *neutral, uint8_t *count, const uint8_t *cities,
                                        const uint8_t *links, const uint8_t *side, const uint8_t *terrain,
                                        const uint16_t *tiles)
{
    W1City list[W1_CITY_COUNT];
    int16_t link_words[W1_CITY_LINKS], classes[128], slots[W1_CITY_LINKS], total = 0, enemy;

    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        list[i].x = (int16_t)w1b_word(cities, 0, (uint16_t)(100 * i));
        list[i].y = (int16_t)w1b_word(cities, 0, (uint16_t)(100 * i + 2));
        list[i].owner = cities[100 * i + 25];
    }
    for (int i = 0; i < W1_CITY_LINKS; ++i) {
        link_words[i] = (int16_t)w1b_word(links, 0, (uint16_t)(12 * city + 2 * i));
        slots[i] = (int16_t)w1b_word(neutral, 0, (uint16_t)(2 * i));
    }
    for (int i = 0; i < 128; ++i) {
        classes[i] = (int16_t)w1b_word(terrain, 0, (uint16_t)(2 * i));
    }
    enemy = w1_find_city_expansion_targets(list, link_words, (uint8_t)w1b_word(side, 0, 0), tiles, classes, slots,
                                           &total);
    for (int i = 0; i < W1_CITY_LINKS; ++i) {
        w1b_put(neutral, 0, (uint16_t)(2 * i), (uint16_t)slots[i]);
    }
    w1b_put(count, 0, 0, (uint16_t)total);
    return enemy;
}
