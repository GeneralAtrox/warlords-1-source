#include <stdint.h>
#include <string.h>

#include "army_dispatch.h"
#include "block_io.h"
#include "block_words.h"
#include "computer/hero_ai.h"
#include "computer/strategy.h"
#include "offensive_orders.h"
#include "savegame.h"

/* Block-form wrappers (lane 4B, retail 2.10) over the live computer-player strategy of segment 27ed. Layouts:
   `cities` = the 80 100-byte records at ds:4632h (W1ProductionCity byte for byte: x, y, defense level +18h, owner
   +19h, vector +56h/+58h, target city +5ah, preferred units +5ch); `armies` = the pool at offset 0 of the far data
   segment 38f4h (24-byte W1Army records), the first `army_count` (word ds:acc8h) of them in use; `items` = the 14
   30-byte W1ItemRecords at ds:217eh; the object list the original rebuilds for each hero = count ds:a86ah, ids
   ds:a97ah, name pointers ds:ae34h; `links` = six words a city at ds:3f8ah (city + 1, -1 unused); `classes` = the
   terrain class words at ds:3934h, indexed by a map word's low seven bits; `tiles` = the map words from offset 42h
   of the segment in ds:9364h (109 a row); `player` = the side word ds:7ea6h; `rng` = the C run-time generator state
   at ds:8fa2h, which the live dice share with 1b90:0026. */

static W1SavedGame p4_game;
static W1ComputerContext p4_context;
static W1Inventory p4_world;
static W1City p4_cities[W1_CITY_COUNT];
static int8_t p4_levels[W1_CITY_COUNT];
static int16_t p4_moves[16], p4_defense[16], p4_hero[16], p4_classes[128], p4_human[8], p4_war[8], p4_restricted[7];

static void words_p4(int16_t *out, const uint8_t *in, int count)
{
    for (int i = 0; i < count; ++i) {
        out[i] = (int16_t)w1b_word(in, 0, (uint16_t)(2 * i));
    }
}

static uint32_t load_rng_p4(const uint8_t *rng)
{
    return (uint32_t)w1b_word(rng, 0, 0) | (uint32_t)w1b_word(rng, 0, 2) << 16;
}

static void store_rng_p4(uint8_t *rng, uint32_t state)
{
    w1b_put(rng, 0, 0, (uint16_t)state);
    w1b_put(rng, 0, 2, (uint16_t)(state >> 16));
}

/* The strategy map's city list: x, y, owner and the defense level byte of every record. */
static void load_city_list_p4(const uint8_t *cities)
{
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        const uint8_t *record = cities + 100 * i;

        p4_cities[i].x = (int16_t)w1b_word(record, 0, 0);
        p4_cities[i].y = (int16_t)w1b_word(record, 0, 2);
        p4_cities[i].owner = record[0x19];
        p4_levels[i] = (int8_t)record[0x18];
    }
}

/* The region scorer's map: the army pool, the movement class words at ds:4376h, the defense bonus words at offset 0
   of the segment in ds:9366h (NULL when the original reads none) and the hero bonus words at offset 16h of the
   segment in ds:9368h. The object list starts empty with no name pointer, so store_list_p4 can tell the slots some
   build wrote. */
static void load_map_p4(W1StrategyMap *map, const uint8_t *army_count, const uint8_t *armies, const uint8_t *movement,
                        const uint8_t *items, const uint8_t *defenses, const uint8_t *heroes)
{
    words_p4(p4_moves, movement, 16);
    memset(p4_defense, 0, sizeof p4_defense);
    if (defenses != NULL) {
        words_p4(p4_defense, defenses, 16);
    }
    words_p4(p4_hero, heroes + 0x16, 10);
    memcpy(p4_world.items, items, sizeof p4_world.items);
    memset(&p4_world.list, 0, sizeof p4_world.list);
    p4_world.list.count = -1;
    map->cities = p4_cities;
    map->defense_levels = p4_levels;
    map->armies = (W1Army *)(uintptr_t)armies;
    map->army_count = (int16_t)w1b_word(army_count, 0, 0);
    map->movement_classes = p4_moves;
    map->defense_bonuses = p4_defense;
    map->hero_bonuses = p4_hero;
    map->inventory = &p4_world;
}

/* The object list globals after the original's last rebuild: the last count, and every id and name pointer slot any
   rebuild wrote (a shorter later list leaves the tail of an earlier one). A name pointer is its item record's
   offset. Nothing is written when no hero was scored. */
static void store_list_p4(uint8_t *count, uint8_t *ids, uint8_t *names)
{
    const W1ObjectList *list = &p4_world.list;

    if (list->count < 0) {
        return;
    }
    w1b_put(count, 0, 0, (uint16_t)list->count);
    for (int i = 0; i < W1_OBJECT_LIST_CAPACITY; ++i) {
        if (list->names[i] != NULL) {
            w1b_put(ids, 0, (uint16_t)(2 * i), (uint16_t)list->ids[i]);
            w1b_put(names, 0, (uint16_t)(2 * i),
                    (uint16_t)(0x217eu + (uint16_t)(list->names[i] - (const char *)p4_world.items)));
        }
    }
}

/* The saved game the offensive orders read: the city records, the side, the army pool, and the side tables at
   ds:20aeh (city counts), ds:7e86h (human words) and ds:cc74h (war targets). */
static void load_game_p4(const uint8_t *cities, const uint8_t *player, const uint8_t *army_count, uint8_t *armies,
                         const uint8_t *counts, const uint8_t *human, const uint8_t *war)
{
    memcpy(p4_game.production.cities, cities, sizeof p4_game.production.cities);
    p4_game.production.player = (int16_t)w1b_word(player, 0, 0);
    p4_game.production.armies = (W1Army *)(uintptr_t)armies;
    p4_game.production.high_water = (int16_t)w1b_word(army_count, 0, 0);
    words_p4(p4_game.city_counts, counts, 8);
    words_p4(p4_game.diplomacy.human, human, 8);
    words_p4(p4_game.diplomacy.war_target, war, 8);
}

/* A far pointer cell (offset, segment): zero in both words is a null pointer. */
static W1Army *far_army_p4(const uint8_t *cell)
{
    uint16_t offset = w1b_word(cell, 0, 0), segment = w1b_word(cell, 0, 2);

    return (offset == 0 && segment == 0) ? NULL : (W1Army *)w1_dos_pointer(segment, offset);
}

/* 27ed:1a36. Strength of the side `owner` (low byte) in the ten-by-ten region at (x, y); the army count goes through
   the near pointer `count`. */
int16_t w1b_region_army_strength(int16_t x, int16_t y, int16_t owner, uint8_t *count, const uint8_t *army_count,
                                 const uint8_t *armies, const uint8_t *movement, const uint8_t *items,
                                 const uint8_t *heroes, uint8_t *list_count, uint8_t *ids, uint8_t *names)
{
    W1StrategyMap map;
    int16_t total = (int16_t)w1b_word(count, 0, 0), strength;

    load_map_p4(&map, army_count, armies, movement, items, NULL, heroes);
    strength = w1_region_army_strength(&map, x, y, (int8_t)owner, &total);
    w1b_put(count, 0, 0, (uint16_t)total);
    store_list_p4(list_count, ids, names);
    return strength;
}

/* 27ed:144c. The computer's city choice for side `side` at (x, y) in `mode` (0 enemy, 1 own, 2 enemy with no foreign
   army within 12): `selected` is the near word with the previous city (its neighbours score more) that takes the
   choice. Also reads the restricted cities ds:4400h (seven words, city + 1), the avoid-computer-opponents word
   ds:2474h and the region scorer's tables. */
int16_t w1b_select_ai_city(int16_t side, int16_t mode, int16_t fly, int16_t x, int16_t y, uint8_t *selected,
                           const uint8_t *cities, const uint8_t *player, const uint8_t *avoid, const uint8_t *human,
                           const uint8_t *war, const uint8_t *restricted, const uint8_t *links, const uint8_t *classes,
                           const uint16_t *tiles, const uint8_t *army_count, const uint8_t *armies,
                           const uint8_t *movement, const uint8_t *items, const uint8_t *defenses,
                           const uint8_t *heroes, uint8_t *list_count, uint8_t *ids, uint8_t *names)
{
    W1StrategyMap map;
    W1DemoHeroAI ai;
    int16_t chosen = (int16_t)w1b_word(selected, 0, 0), result;

    memset(&ai, 0, sizeof ai);
    load_city_list_p4(cities);
    load_map_p4(&map, army_count, armies, movement, items, defenses, heroes);
    words_p4(p4_classes, classes, 128);
    words_p4(p4_human, human, 8);
    words_p4(p4_war, war, 8);
    words_p4(p4_restricted, restricted, 7);
    ai.map = &map;
    ai.tiles = tiles;
    ai.terrain_classes = p4_classes;
    ai.human = p4_human;
    ai.war_targets = p4_war;
    ai.city_links = (const int16_t (*)[W1_CITY_LINKS])(const void *)links;
    ai.restricted_cities = p4_restricted;
    ai.player = (int16_t)w1b_word(player, 0, 0);
    ai.avoid_computer_opponents = (int16_t)w1b_word(avoid, 0, 0);
    result = w1_select_ai_city(W1_RETAIL_210, &ai, side, mode, fly != 0, x, y, &chosen);
    w1b_put(selected, 0, 0, (uint16_t)chosen);
    store_list_p4(list_count, ids, names);
    return result;
}

/* 27ed:1770. A flying assault from city `origin` within 40 tiles of the city in the near word `target` may switch
   to a city of the strongest rival whose neighbours are all the rival's or neutral. */
int16_t w1b_choose_flying_target(int16_t origin, uint8_t *target, const uint8_t *cities, const uint8_t *player,
                                 const uint8_t *counts, const uint8_t *human, const uint8_t *war, const uint8_t *links,
                                 const uint8_t *army_count, uint8_t *armies, uint8_t *rng)
{
    int16_t chosen = (int16_t)w1b_word(target, 0, 0), result;
    uint32_t state = load_rng_p4(rng);

    load_game_p4(cities, player, army_count, armies, counts, human, war);
    p4_context.ai.city_links = (const int16_t (*)[W1_CITY_LINKS])(const void *)links;
    result = (int16_t)w1_choose_flying_target(&p4_game, &p4_context, origin, &chosen, &state);
    w1b_put(target, 0, 0, (uint16_t)chosen);
    store_rng_p4(rng, state);
    return result;
}

/* 27ed:11c8. Every city whose planning order (words at ds:afbeh) is 6 sends the side's armies on its tile to its
   target city and may drop its standing target. Also reads the difficulty words ds:7e96h, the player records at
   ds:20deh (20 bytes: gold +2, reserve +10h), the word ds:2474h and the movement class words ds:4376h. Returns 1. */
uint16_t w1b_launch_ready_assaults(uint8_t *cities, const uint8_t *player, const uint8_t *levels,
                                   const uint8_t *players, const uint8_t *surrender, const uint8_t *human,
                                   const uint8_t *counts, const uint8_t *war, const uint8_t *orders,
                                   const uint8_t *movement, const uint8_t *links, const uint8_t *army_count,
                                   uint8_t *armies, uint8_t *rng)
{
    W1CityPlanning plan;
    uint32_t state = load_rng_p4(rng);

    memset(&plan, 0, sizeof plan);
    load_game_p4(cities, player, army_count, armies, counts, human, war);
    words_p4(p4_game.difficulty, levels, 8);
    memcpy(p4_game.player_records, players, sizeof p4_game.player_records);
    p4_game.surrender_offered = (int16_t)w1b_word(surrender, 0, 0);
    words_p4(p4_context.movement, movement, 16);
    p4_context.ai.city_links = (const int16_t (*)[W1_CITY_LINKS])(const void *)links;
    words_p4(plan.orders, orders, W1_CITY_COUNT);
    w1_launch_ready_assaults(&p4_game, &p4_context, &plan, &state);
    memcpy(cities, p4_game.production.cities, sizeof p4_game.production.cities);
    store_rng_p4(rng, state);
    return 1;
}

/* 27ed:0eec. The marching group (leader far pointer ds:b2e2h, eight member far pointers at ds:b2bah) with order
   `goal` from city `prior` may be sent elsewhere; members left without a city are released (upkeep words ds:20beh).
   `special` says the group has no regular army. Also reads the war targets ds:cc74h. */
int16_t w1b_redirect_retail_march(int16_t prior, int16_t goal, int16_t special, const uint8_t *leader,
                                  const uint8_t *slots, const uint8_t *cities, const uint8_t *player,
                                  const uint8_t *war, uint8_t *upkeep, const uint8_t *links, const uint8_t *classes,
                                  const uint16_t *tiles)
{
    W1ArmyMarch march;
    W1StrategyMap map;
    W1DemoHeroAI ai;
    int16_t result;

    memset(&march, 0, sizeof march);
    memset(&map, 0, sizeof map);
    memset(&ai, 0, sizeof ai);
    load_city_list_p4(cities);
    memcpy(p4_game.production.cities, cities, sizeof p4_game.production.cities);
    p4_game.production.player = (int16_t)w1b_word(player, 0, 0);
    p4_game.production.tiles = (uint16_t *)(uintptr_t)tiles;
    words_p4(p4_game.diplomacy.war_target, war, 8);
    words_p4(p4_game.production.upkeep, upkeep, 8);
    words_p4(p4_classes, classes, 128);
    map.cities = p4_cities;
    ai.map = &map;
    ai.tiles = tiles;
    ai.terrain_classes = p4_classes;
    ai.city_links = (const int16_t (*)[W1_CITY_LINKS])(const void *)links;
    march.selected.leader = far_army_p4(leader);
    for (int i = 0; i < 8; ++i) {
        W1Army *member = far_army_p4(slots + 4 * i);

        if (member != NULL) {
            march.selected.slot[march.count++] = member;
        }
    }
    march.current_order = goal;
    march.previous_order = prior;
    march.special_group = special;
    result = (int16_t)w1_redirect_retail_march(&p4_game, &ai, &march, NULL);
    for (int i = 0; i < 8; ++i) {
        w1b_put(upkeep, 0, (uint16_t)(2 * i), (uint16_t)p4_game.production.upkeep[i]);
    }
    return result;
}
