#include <stdint.h>
#include <string.h>

#include "battlefield.h"
#include "block_io.h"
#include "block_words.h"
#include "city_reinforcements.h"
#include "computer/city_strategy.h"
#include "savegame.h"

/* Block-form wrappers (lane 4B, retail 2.10) over the live reinforcement planner. The 80 city records at ds:4632h
   match W1ProductionCity; the planner's three tables (incoming bytes ds:a1f8h, roles ds:a248h, strength words
   ds:a298h) are one 320-byte block in W1Reinforcements' order; the region strength (27ed:19d8) reads the army
   records at the segment word ds:9362h (W1Army), their count ds:acc8h, the items ds:217eh, the defence bonus words
   at the segment ds:9366h and the hero bonus words at offset 16h of the segment ds:9368h, and leaves the object
   list (count ds:a86ah, ids ds:a97ah, name pointers ds:ae34h). City orders are the 80 words at ds:afbeh. */

#define ITEMS_AT_P3C5 0x217eu

static W1SavedGame a_game;
static W1ComputerContext a_ai;
static W1Reinforcements a_supply;
static W1CityPlanning a_plan;
static W1Inventory a_items;
static W1City a_cities[W1_CITY_COUNT];
static int8_t a_levels[W1_CITY_COUNT];
static int16_t a_defense[16], a_heroes[16];

static void words_in_p3c5a(int16_t *out, const uint8_t *words, int count)
{
    for (int i = 0; i < count; ++i) {
        out[i] = (int16_t)w1b_word(words, 0, (uint16_t)(2 * i));
    }
}

static void words_out_p3c5a(uint8_t *words, const int16_t *in, int count)
{
    for (int i = 0; i < count; ++i) {
        w1b_put(words, 0, (uint16_t)(2 * i), (uint16_t)in[i]);
    }
}

/* The city table, the side, the war targets, the movement classes and the city links, and the planner tables. */
static void load_plan_p3c5a(const uint8_t *cities, const uint8_t *side, const uint8_t *targets,
                            const uint8_t *movement, const uint8_t *links, const uint8_t *supply)
{
    memcpy(a_game.production.cities, cities, sizeof a_game.production.cities);
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        a_cities[i].x = a_game.production.cities[i].x;
        a_cities[i].y = a_game.production.cities[i].y;
        a_cities[i].owner = (uint8_t)a_game.production.cities[i].owner;
        a_levels[i] = a_game.production.cities[i].defense;
    }
    a_game.production.player = (int16_t)w1b_word(side, 0, 0);
    words_in_p3c5a(a_game.diplomacy.war_target, targets, 8);
    words_in_p3c5a(a_ai.movement, movement, 16);
    a_ai.ai.city_links = (const int16_t (*)[W1_CITY_LINKS])(const void *)links;
    if (supply == NULL) {
        return;
    }
    memcpy(a_supply.incoming, supply, W1_CITY_COUNT);
    memcpy(a_supply.roles, supply + W1_CITY_COUNT, W1_CITY_COUNT);
    words_in_p3c5a(a_supply.strength, supply + 2 * W1_CITY_COUNT, W1_CITY_COUNT);
}

/* What the region strength reads: armies, items and the two bonus tables. */
static void load_region_p3c5a(const uint8_t *count, uint8_t *armies, const uint8_t *items, const uint8_t *defenses,
                              const uint8_t *heroes)
{
    memcpy(a_items.items, items, sizeof a_items.items);
    memset(&a_items.list, 0, sizeof a_items.list);
    a_items.list.count = -1;
    words_in_p3c5a(a_defense, defenses, 16);
    words_in_p3c5a(a_heroes, heroes + 0x16, 16);
    a_ai.map.cities = a_cities;
    a_ai.map.defense_levels = a_levels;
    a_ai.map.armies = (W1Army *)(void *)armies;
    a_ai.map.army_count = (int16_t)w1b_word(count, 0, 0);
    a_ai.map.movement_classes = a_ai.movement;
    a_ai.map.defense_bonuses = a_defense;
    a_ai.map.hero_bonuses = a_heroes;
    a_ai.map.inventory = &a_items;
}

/* The planner tables and the object list back. Every entry some rebuild of the list wrote goes back (a later,
   shorter list leaves the original's older entries in place); a list never rebuilt leaves the globals alone, and a
   name pointer becomes its item record's offset. */
static void store_plan_p3c5a(uint8_t *supply, uint8_t *list_count, uint8_t *ids, uint8_t *names)
{
    const W1ObjectList *list = &a_items.list;

    if (supply != NULL) {
        memcpy(supply, a_supply.incoming, W1_CITY_COUNT);
        memcpy(supply + W1_CITY_COUNT, a_supply.roles, W1_CITY_COUNT);
        words_out_p3c5a(supply + 2 * W1_CITY_COUNT, a_supply.strength, W1_CITY_COUNT);
    }
    if (list->count < 0) {
        return;
    }
    w1b_put(list_count, 0, 0, (uint16_t)list->count);
    for (int i = 0; i < W1_OBJECT_LIST_CAPACITY && list->names[i] != NULL; ++i) {
        uint16_t at = (uint16_t)(ITEMS_AT_P3C5 + (uint16_t)(list->names[i] - (const char *)a_items.items));

        w1b_put(ids, 0, (uint16_t)(2 * i), (uint16_t)list->ids[i]);
        w1b_put(names, 0, (uint16_t)(2 * i), at);
    }
}

/* Production: the player records (gold), the turn word ds:b6d4h, the enhancement words ds:209eh, the city orders
   and the dice state ds:8fa2h. */
static uint32_t load_orders_p3c5a(const uint8_t *players, const uint8_t *turn, const uint8_t *enhance,
                                  const uint8_t *orders, const uint8_t *rng)
{
    memcpy(a_game.player_records, players, sizeof a_game.player_records);
    a_game.turn = (int16_t)w1b_word(turn, 0, 0);
    words_in_p3c5a(a_game.enhance, enhance, 8);
    words_in_p3c5a(a_plan.orders, orders, W1_CITY_COUNT);
    return (uint32_t)w1b_word(rng, 0, 0) | (uint32_t)w1b_word(rng, 0, 2) << 16;
}

static void store_orders_p3c5a(uint8_t *cities, uint8_t *players, uint8_t *orders, uint8_t *rng, uint32_t state)
{
    memcpy(cities, a_game.production.cities, sizeof a_game.production.cities);
    memcpy(players, a_game.player_records, sizeof a_game.player_records);
    words_out_p3c5a(orders, a_plan.orders, W1_CITY_COUNT);
    w1b_put(rng, 0, 0, (uint16_t)state);
    w1b_put(rng, 0, 2, (uint16_t)(state >> 16));
}

/* 29b2:0f04. Fills the planner tables for city `source`: incoming vectors per city of the side, then role 1 for the
   source itself (unless `assault`), role 3 with the target's region strength (less 10 per link to the war target)
   for a city with a target whose class the source can build strongly, or role 2 for a city whose third preferred
   word is below 2; the strength word is that word for roles 1 and 2. */
void w1b_assess_reinforcement_cities(int16_t source, int16_t assault, uint8_t *supply, const uint8_t *cities,
                                     const uint8_t *side, const uint8_t *targets, const uint8_t *movement,
                                     const uint8_t *links, const uint8_t *count, uint8_t *armies,
                                     const uint8_t *items, const uint8_t *defenses, const uint8_t *heroes,
                                     uint8_t *list_count, uint8_t *ids, uint8_t *names)
{
    load_plan_p3c5a(cities, side, targets, movement, links, supply);
    load_region_p3c5a(count, armies, items, defenses, heroes);
    w1_assess_reinforcement_cities(&a_game, &a_ai, source, assault, &a_supply);
    store_plan_p3c5a(supply, list_count, ids, names);
}

/* 29b2:0cd6. Feeds the assault from city `source`: with `dest` -1 the planner tables are refilled (29b2:0f04) and,
   when fewer than two vectors come in, the weakest other assault city of the same class with fewer than four
   becomes the destination (the source drops its target, order 4). The strongest unit of the source's assault class
   is then queued (original 29b2:0278: gold, turn, enhancement), the dice taking 1d2 off a flyer's score. */
void w1b_supply_assault(int16_t source, int16_t dest, uint8_t *supply, uint8_t *cities, const uint8_t *side,
                        const uint8_t *targets, const uint8_t *movement, const uint8_t *links, const uint8_t *count,
                        uint8_t *armies, const uint8_t *items, const uint8_t *defenses, const uint8_t *heroes,
                        uint8_t *list_count, uint8_t *ids, uint8_t *names, uint8_t *players, const uint8_t *turn,
                        const uint8_t *enhance, uint8_t *orders, uint8_t *rng)
{
    uint32_t state;

    load_plan_p3c5a(cities, side, targets, movement, links, supply);
    load_region_p3c5a(count, armies, items, defenses, heroes);
    state = load_orders_p3c5a(players, turn, enhance, orders, rng);
    supply_assault(&a_game, &a_ai, &a_plan, &a_supply, source, dest, &state);
    store_plan_p3c5a(supply, list_count, ids, names);
    store_orders_p3c5a(cities, players, orders, rng, state);
}

/* 29b2:10f4. Where city `source` (able to build a strong unit) sends reinforcements: its vector is cleared, the
   planner tables refilled (29b2:0f04), then a weak defensive city without incoming wins outright, else the
   weakest assault city, else the defensive city furthest below its reserve (29b2:0350, plus a 1d2 roll). The
   source itself takes order 2 and a strong unit; another city order 4 and either the assault supply (29b2:0cd6)
   or a strong unit vectored there (29b2:0b8e). 29b2:0350 may raze (counts ds:20aeh, difficulty ds:7e96h, prices
   at the segment ds:936ch, income ds:20ceh, hostility ds:b804h, the map behind ds:9398h). */
void w1b_select_reinforcement_city(int16_t source, uint8_t *supply, uint8_t *cities, const uint8_t *side,
                                   const uint8_t *targets, const uint8_t *movement, const uint8_t *links,
                                   const uint8_t *count, uint8_t *armies, const uint8_t *items,
                                   const uint8_t *defenses, const uint8_t *heroes, uint8_t *list_count,
                                   uint8_t *ids, uint8_t *names, uint8_t *players, const uint8_t *turn,
                                   const uint8_t *enhance, uint8_t *orders, uint8_t *rng, uint8_t *counts,
                                   const uint8_t *difficulty, const uint8_t *prices, uint8_t *income,
                                   uint8_t *hostility, uint16_t *tiles)
{
    static W1CityStrategyRules rules;
    uint32_t state;

    load_plan_p3c5a(cities, side, targets, movement, links, supply);
    load_region_p3c5a(count, armies, items, defenses, heroes);
    state = load_orders_p3c5a(players, turn, enhance, orders, rng);
    words_in_p3c5a(rules.defense_price, prices, 11);
    words_in_p3c5a(a_game.city_counts, counts, 8);
    words_in_p3c5a(a_game.difficulty, difficulty, 8);
    words_in_p3c5a(a_game.income, income, 8);
    words_in_p3c5a(&a_game.diplomacy.hostility[0][0], hostility, 64);
    a_game.production.tiles = tiles;
    select_reinforcement_city(&a_game, &a_ai, &rules, &a_plan, &a_supply, source, &state);
    store_plan_p3c5a(supply, list_count, ids, names);
    store_orders_p3c5a(cities, players, orders, rng, state);
    words_out_p3c5a(counts, a_game.city_counts, 8);
    words_out_p3c5a(income, a_game.income, 8);
    words_out_p3c5a(hostility, &a_game.diplomacy.hostility[0][0], 64);
}

/* A far pointer cell (offset, segment) of the selection: zero in both words is no army. */
static W1Army *far_army_p3c5a(const uint8_t *cell)
{
    uint16_t offset = w1b_word(cell, 0, 0), segment = w1b_word(cell, 0, 2);

    return (offset == 0 && segment == 0) ? NULL : (W1Army *)w1_dos_pointer(segment, offset);
}

/* 29b2:1566. From turn 20 (ds:b6d4h) the selected army (far pointer ds:b2e2h) bound for city +14h from home city
   +16h (found at the side's capital, player words +6 and +8, when -1) gives up an assault on a non-island target
   that its stack (27ed:1a36 at the army's tile) cannot take, the target's region strength (27ed:19d8) less 10
   times 1.5 being below it: a weaker linked city of the war target, or one claimed (+52h) by the side, that lies
   nearly on the way becomes the order (+14h) of every army of the eight selection pointers at ds:b2bah, and 0 is
   returned; else 1. */
int16_t w1b_reconsider_city_assault(const uint8_t *turn, const uint8_t *leader, const uint8_t *slots,
                                    const uint8_t *cities, const uint8_t *side, const uint8_t *players,
                                    const uint8_t *targets, const uint8_t *movement, const uint8_t *links,
                                    const uint8_t *count, uint8_t *armies, const uint8_t *items,
                                    const uint8_t *defenses, const uint8_t *heroes, uint8_t *list_count,
                                    uint8_t *ids, uint8_t *names)
{
    static W1Selection selection;
    W1BattleRules rules;
    W1BattleState war;
    int16_t result;

    load_plan_p3c5a(cities, side, targets, movement, links, NULL);
    load_region_p3c5a(count, armies, items, defenses, heroes);
    memcpy(a_game.player_records, players, sizeof a_game.player_records);
    a_game.turn = (int16_t)w1b_word(turn, 0, 0);
    selection.leader = far_army_p3c5a(leader);
    for (int i = 0; i < 8; ++i) {
        selection.slot[i] = far_army_p3c5a(slots + 4 * i);
    }
    memset(&rules, 0, sizeof rules);
    memset(&war, 0, sizeof war);
    rules.city_links = a_ai.ai.city_links;
    war.edition = W1_RETAIL_210;
    war.game = &a_game;
    war.selection = &selection;
    war.rules = &rules;
    result = w1_reconsider_city_assault(&war, &a_ai.map);
    store_plan_p3c5a(NULL, list_count, ids, names);
    return result;
}
