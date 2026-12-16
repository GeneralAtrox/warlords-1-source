#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_io.h"
#include "block_words.h"
#include "computer_strategy.h"
#include "retail_hero_orders.h"

/* Block-form wrappers (retail 2.10) over the live computer hero and special-army orders (segment 1d88h) and the
   conversion legacy_p3c_a12.c and legacy_p3c_a13.c share. Every global is reached by its DOS address, so a spec
   declares the whole set. DGROUP: upkeep 20beh, player records 20deh, items 217eh, surrender word 2474h, Seer and
   Oracle words 2478h/247ah, terrain classes 3934h, ruin preferences 3a60h (alternate flags), 3a68h and 3a98h (six
   ranked sites a side), city links 3f8ah, movement classes 4376h, restricted cities 4400h, cities 4632h, hero slots
   65beh, human 7e86h, difficulty 7e96h, side 7ea6h, sites 7ec6h, dice state 8fa2h, the object list a86ah a97ah
   ae34h, high water acc8h, turn b6d4h, hero count b8c4h, war targets cc74h, and the planner's hero count a056h and
   current city a058h. Segments: the armies 38f4h (24-byte records), the map 309dh (words from 42h), the defense
   and hero bonus words 3043h:0000h (21 words, the hero bonus from 16h). The live context is refreshed from these
   exactly as the computer turn refreshes it (w1_refresh_computer_context). */

enum { ARMY_P3C11 = W1C_ARMY_SEG, MAP_P3C11 = W1C_MAP_SEG, RULES_P3C11 = W1C_ADDR(0x3043, 0x2b12), NO_LIST_P3C11 = -32768 };

static W1SavedGame game_p3c11;
static W1ComputerContext ai_p3c11;
static W1ComputerRules rules_p3c11;
static W1PlayerRules player_p3c11;
static uint32_t rng_p3c11;

static uint8_t *ds_p3c11(uint16_t offset)
{
    return (uint8_t *)w1_near_pointer(offset);
}

int16_t w1b_word_p3c11(uint16_t offset)
{
    return (int16_t)w1b_word(ds_p3c11(offset), 0, 0);
}

void w1b_put_p3c11(uint16_t offset, int value)
{
    w1b_put(ds_p3c11(offset), 0, 0, (uint16_t)value);
}

static void words_in_p3c11(int16_t *words, uint16_t offset, int count)
{
    memcpy(words, ds_p3c11(offset), sizeof *words * (size_t)count);
}

static void words_out_p3c11(uint16_t offset, const int16_t *words, int count)
{
    memcpy(ds_p3c11(offset), words, sizeof *words * (size_t)count);
}

/* The army record a far pointer (offset, segment) names. */
W1Army *w1b_army_p3c11(uint16_t offset, uint16_t segment)
{
    return offset || segment ? (W1Army *)w1_dos_pointer(segment, offset) : NULL;
}

/* The live game and computer context over the DOS globals; the armies and the map are the blocks themselves. */
W1SavedGame *w1b_load_ai_p3c11(W1ComputerContext **ai, uint32_t **rng)
{
    W1SavedGame *g = &game_p3c11;
    W1Production *w = &g->production;
    W1Inventory *inventory = &g->inventory;
    const uint8_t *alternate = ds_p3c11(W1C_ADDR(0x3a60, 0x30f2)), *ranks = ds_p3c11(W1C_ADDR(0x3a68, 0x30fa)), *other = ds_p3c11(W1C_ADDR(0x3a98, 0x312a));

    memcpy(w->cities, ds_p3c11(W1C_ADDR(0x4632, 0x3a90)), sizeof w->cities);
    words_in_p3c11(w->upkeep, W1C_ADDR(0x20be, 0x17ba), 8);
    w->armies = (W1Army *)w1_dos_pointer(ARMY_P3C11, 0);
    w->tiles = (uint16_t *)w1_dos_pointer(MAP_P3C11, 0x42);
    w->high_water = w1b_word_p3c11(W1C_ADDR(0xacc8, 0x9f6a));
    w->player = w1b_word_p3c11(W1C_ADDR(0x7ea6, 0x7378));
    memcpy(inventory->items, ds_p3c11(W1C_ADDR(0x217e, 0x187a)), sizeof inventory->items);
    memcpy(inventory->sites, ds_p3c11(W1C_ADDR(0x7ec6, 0x7398)), sizeof inventory->sites);
    memcpy(inventory->hero_active, ds_p3c11(W1C_ADDR(0x65be, 0x5a28)), sizeof inventory->hero_active);
    inventory->hero_count = w1b_word_p3c11(W1C_ADDR(0xb8c4, 0xaaf0));
    inventory->list.count = NO_LIST_P3C11;
    for (int i = 0; i < W1_OBJECT_LIST_CAPACITY; ++i)
        inventory->list.names[i] = NULL;
    words_in_p3c11(g->diplomacy.human, W1C_ADDR(0x7e86, 0x7358), 8);
    words_in_p3c11(g->diplomacy.war_target, W1C_ADDR(0xcc74, 0xbea0), 8);
    words_in_p3c11(g->difficulty, W1C_ADDR(0x7e96, 0x7368), 8);
    memcpy(g->player_records, ds_p3c11(W1C_ADDR(0x20de, 0x17da)), sizeof g->player_records);
    g->turn = w1b_word_p3c11(W1C_ADDR(0xb6d4, 0xa8f6));
    g->surrender_offered = w1b_word_p3c11(W1C_ADDR(0x2474, 0x1b6e));
    g->seer_used = w1b_word_p3c11(W1C_ADDR(0x2478, 0x1b72));
    g->oracle_used = w1b_word_p3c11(W1C_ADDR(0x247a, 0x1b74));
    words_in_p3c11(player_p3c11.terrain, W1C_ADDR(0x3934, 0x2fc6), 128);
    memcpy(player_p3c11.city_links, ds_p3c11(W1C_ADDR(0x3f8a, 0x3456)), sizeof player_p3c11.city_links);
    words_in_p3c11(rules_p3c11.restricted, W1C_ADDR(0x4400, 0x388c), 7);
    rules_p3c11.outside_order = -1;
    words_in_p3c11(ai_p3c11.movement, W1C_ADDR(0x4376, 0x3842), 16);
    memcpy(ai_p3c11.bonuses, w1_dos_pointer(RULES_P3C11, 0), sizeof ai_p3c11.bonuses);
    for (int s = 0; s < 8; ++s) {
        ai_p3c11.preferences[s].use_alternate = alternate[s];
        for (int i = 0; i < W1_RUIN_RANKS; ++i) {
            ai_p3c11.preferences[s].ranked_sites[0][i] = ranks[6 * s + i];
            ai_p3c11.preferences[s].ranked_sites[1][i] = other[6 * s + i];
        }
    }
    rng_p3c11 = (uint32_t)(uint16_t)w1b_word_p3c11(W1C_ADDR(0x8fa2, 0x8478)) | ((uint32_t)(uint16_t)w1b_word_p3c11(W1C_ADDR(0x8fa4, 0x847a)) << 16);
    w1_refresh_computer_context(&ai_p3c11, &rules_p3c11, &player_p3c11, g);
    *ai = &ai_p3c11;
    *rng = &rng_p3c11;
    return g;
}

void w1b_store_ai_p3c11(void)
{
    const W1SavedGame *g = &game_p3c11;
    const W1Inventory *inventory = &g->inventory;
    uint8_t *alternate = ds_p3c11(W1C_ADDR(0x3a60, 0x30f2));

    memcpy(ds_p3c11(W1C_ADDR(0x4632, 0x3a90)), g->production.cities, sizeof g->production.cities);
    words_out_p3c11(W1C_ADDR(0x20be, 0x17ba), g->production.upkeep, 8);
    w1b_put_p3c11(W1C_ADDR(0xacc8, 0x9f6a), g->production.high_water);
    memcpy(ds_p3c11(W1C_ADDR(0x217e, 0x187a)), inventory->items, sizeof inventory->items);
    memcpy(ds_p3c11(W1C_ADDR(0x7ec6, 0x7398)), inventory->sites, sizeof inventory->sites);
    memcpy(ds_p3c11(W1C_ADDR(0x65be, 0x5a28)), inventory->hero_active, sizeof inventory->hero_active);
    w1b_put_p3c11(W1C_ADDR(0xb8c4, 0xaaf0), inventory->hero_count);
    memcpy(ds_p3c11(W1C_ADDR(0x20de, 0x17da)), g->player_records, sizeof g->player_records);
    w1b_put_p3c11(W1C_ADDR(0x2478, 0x1b72), g->seer_used);
    w1b_put_p3c11(W1C_ADDR(0x247a, 0x1b74), g->oracle_used);
    for (int s = 0; s < 8; ++s)
        alternate[s] = ai_p3c11.preferences[s].use_alternate;
    /* Every entry any list build wrote (an item name, never NULL), also past the last build's count. */
    for (int i = 0; i < W1_OBJECT_LIST_CAPACITY; ++i) {
        if (inventory->list.names[i]) {
            w1b_put_p3c11((uint16_t)(W1C_ADDR(0xa97a, 0x9c6c) + 2 * i), inventory->list.ids[i]);
            w1b_put_p3c11((uint16_t)(W1C_ADDR(0xae34, 0xa0cc) + 2 * i),
                          W1C_ADDR(0x217e, 0x187a) + (int)(inventory->list.names[i] - inventory->items[0].name));
        }
    }
    if (inventory->list.count != NO_LIST_P3C11)
        w1b_put_p3c11(W1C_ADDR(0xa86a, 0x9b5a), inventory->list.count);
    w1b_put_p3c11(W1C_ADDR(0x8fa2, 0x8478), (int)(rng_p3c11 & 0xffffu));
    w1b_put_p3c11(W1C_ADDR(0x8fa4, 0x847a), (int)(rng_p3c11 >> 16));
}

/* 1d88:1f5a. The Warlord strike for the hero at the far pointer (offset, segment). */
int16_t w1b_assign_warlord_strike(uint16_t hero, uint16_t segment)
{
    W1ComputerContext *ai;
    uint32_t *rng;
    W1SavedGame *g = w1b_load_ai_p3c11(&ai, &rng);
    int side = g->production.player;
    int16_t result = w1_assign_warlord_strike(&ai->map, w1b_army_p3c11(hero, segment), (uint8_t)side,
                                              g->difficulty[side], g->diplomacy.war_target[side],
                                              g->diplomacy.human, rng);

    w1b_store_ai_p3c11();
    return result;
}

/* 1d88:1c60. The ruin or item errand (or the strike) for the hero at the far pointer (offset, segment). */
int16_t w1b_assign_hero_errand(uint16_t hero, uint16_t segment)
{
    W1ComputerContext *ai;
    uint32_t *rng;
    W1SavedGame *g = w1b_load_ai_p3c11(&ai, &rng);
    int side = g->production.player;
    int16_t result = w1_assign_hero_errand(&ai->map, &ai->targets, w1b_army_p3c11(hero, segment), (uint8_t)side,
                                           g->difficulty[side], g->diplomacy.war_target[side],
                                           g->diplomacy.human, rng);

    w1b_store_ai_p3c11();
    return result;
}

/* 1d88:119a. The special army in `slot`; the current city is ds:a058h, the hero count ds:a056h. */
int16_t w1b_plan_retail_special_army(int16_t slot)
{
    W1ComputerContext *ai;
    uint32_t *rng;
    W1SavedGame *g = w1b_load_ai_p3c11(&ai, &rng);
    int16_t result = (int16_t)w1_plan_retail_special_army(g, ai, slot, w1b_word_p3c11(0xa058),
                                                          w1b_word_p3c11(0xa056), rng);

    w1b_store_ai_p3c11();
    return result;
}

/* 1d88:0868. The army in `slot` standing in `city` supports a linked assault (special: not a hero). */
void w1b_support_city_assault(int16_t slot, int16_t city, int16_t special)
{
    W1ComputerContext *ai;
    uint32_t *rng;
    W1SavedGame *g = w1b_load_ai_p3c11(&ai, &rng);

    w1_support_city_assault(g, ai, slot, city, special, w1b_word_p3c11(0xa056), rng);
    w1b_store_ai_p3c11();
}

/* 1d88:0a46. The hero in `slot` standing in `city` gathers or sends its flying escort. */
int16_t w1b_rally_hero_escort(int16_t slot, int16_t city)
{
    W1ComputerContext *ai;
    uint32_t *rng;
    W1SavedGame *g = w1b_load_ai_p3c11(&ai, &rng);
    int16_t result = (int16_t)w1_rally_hero_escort(g, ai, slot, city, w1b_word_p3c11(0xa056), rng);

    w1b_store_ai_p3c11();
    return result;
}
