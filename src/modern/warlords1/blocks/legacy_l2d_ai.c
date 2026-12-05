#include <stdint.h>
#include <string.h>

#include "army_dispatch.h"
#include "block_io.h"
#include "block_words.h"
#include "computer/hero_ai.h"
#include "computer/strategy.h"
#include "exploration.h"
#include "inventory.h"
#include "retail_hero_orders.h"
#include "savegame.h"
#include "warlords1.h"

/* Block-form wrappers (legacy list 2d, retail 2.10) over the rebuilt modern computer-player helpers. The magic
   item records at ds:217eh are 30 bytes (x at +1ah, y at +1ch, value +15h, location +16h, carrier +18h) and match
   W1ItemRecord; the army records (24 bytes) match W1Army; the map words start at offset 42h of the segment word at
   ds:9372h (109 words a row). */

static W1Inventory ai_inventory;
static W1SavedGame ai_game;

/* 1d88:109c. Every unit of the side standing on the same tile as army `slot` (and a flying class or a hero) gets
   `destination` as its order, unless the army at `slot` has flag 80h. `movement` is the table at ds:4376h. */
void w1b_order_flying_escorts(int16_t slot, uint16_t destination, const uint8_t *side, const uint8_t *count,
                              uint8_t *armies, const uint8_t *movement)
{
    W1StrategyMap map;
    int16_t classes[16];

    memset(&map, 0, sizeof map);
    memcpy(classes, movement, sizeof classes);
    map.armies = (W1Army *)(uintptr_t)armies;
    map.army_count = (int16_t)w1b_word(count, 0, 0);
    map.movement_classes = classes;
    w1_order_flying_escorts(&map, (int8_t)side[0], slot, (int16_t)destination);
}

/* 1d88:166e. Items lying at (x, y) go to the lowest-slot hero standing there. */
void w1b_pick_up_tile_items(int16_t x, int16_t y, uint8_t *items, const uint8_t *count, const uint8_t *armies)
{
    memcpy(ai_inventory.items, items, sizeof ai_inventory.items);
    w1_pick_up_tile_items(&ai_inventory, (const W1Army *)(uintptr_t)armies, (int16_t)w1b_word(count, 0, 0), x, y);
    memcpy(items, ai_inventory.items, sizeof ai_inventory.items);
}

/* 1d88:152d. Best lying item for a hero at (x, y); `terrain` is the class table at ds:3934h indexed by the map
   word's low seven bits at the item's tile. Writes distance and index through the two pointers on success. */
uint16_t w1b_select_ai_item(int16_t x, int16_t y, uint8_t *distance, uint8_t *index, int16_t allow_difficult,
                            const uint8_t *items, const uint8_t *terrain, const uint16_t *tiles)
{
    W1MagicItem list[W1_MAGIC_ITEMS];
    int16_t dist = (int16_t)w1b_word(distance, 0, 0), found = (int16_t)w1b_word(index, 0, 0);
    int16_t result;

    memset(list, 0, sizeof list);
    for (int i = 0; i < W1_MAGIC_ITEMS; ++i) {
        const uint8_t *record = items + 30 * i;

        list[i].value = (int8_t)record[0x15];
        list[i].state = record[0x16];
        list[i].x = (int16_t)w1b_word(record, 0, 0x1a);
        list[i].y = (int16_t)w1b_word(record, 0, 0x1c);
        if (list[i].state == 1) {
            uint16_t tile = tiles[list[i].y * 109 + list[i].x];

            list[i].terrain_class = (int16_t)w1b_word(terrain, 0, (uint16_t)(2 * (tile & 0x7f)));
        }
    }
    result = w1_select_ai_item(list, x, y, allow_difficult != 0, &dist, &found);
    w1b_put(distance, 0, 0, (uint16_t)dist);
    w1b_put(index, 0, 0, (uint16_t)found);
    return result ? 1 : 0;
}

/* 1d88:1751. Has the march order (a target id: 81..99 nothing, 100..139 a ruin, 200..213 an item lying on the
   ground) run out? The ruin table at ds:7ec6h (28 bytes a record, x and y first) gives the ruin's tile, explored
   when bit 15 of its map word is set; the seer and oracle words are ds:2478h and ds:247ah. Item orders beyond the
   ruin table read the same table's alias rows, which the modern code takes from its fixed index list. */
uint16_t w1b_retail_march_order_expired(int16_t order, const uint8_t *items, const uint8_t *ruins,
                                        const uint8_t *seer, const uint8_t *oracle, const uint16_t *tiles)
{
    static W1Ruin sites[W1_RUIN_COUNT];
    W1ExplorationTargets exploration;
    W1DemoHeroAI ai;
    int id = order - 100;

    memset(&ai, 0, sizeof ai);
    memset(&exploration, 0, sizeof exploration);
    memset(sites, 0, sizeof sites);
    for (int i = 0; i < W1_MAGIC_ITEMS; ++i) {
        ai_game.inventory.items[i].location = items[30 * i + 0x16];
    }
    if ((unsigned)id < W1_RUIN_COUNT) {
        uint16_t x = w1b_word(ruins, 0, (uint16_t)(28 * id)), y = w1b_word(ruins, 0, (uint16_t)(28 * id + 2));

        sites[id].explored = (tiles[y * 109 + x] & 0x8000u) != 0;
    }
    exploration.ruins = sites;
    ai.exploration = &exploration;
    ai_game.seer_used = (int16_t)w1b_word(seer, 0, 0);
    ai_game.oracle_used = (int16_t)w1b_word(oracle, 0, 0);
    ai_game.production.tiles = (uint16_t *)(uintptr_t)tiles;
    ai_game.production.high_water = 0;
    return (uint16_t)w1_retail_march_order_expired(&ai_game, &ai, order, NULL);
}

/* 1d88:12d6. Best ruin for a hero at (x, y): the 40 ruin records at ds:7ec6h (28 bytes: x, y, type at +18h), explored
   when bit 15 of the map word under it is set, the seer and oracle words ds:2478h and ds:247ah, the side's ranked
   sites (bytes at ds:3a68h + 6 * side, or at ds:3a98h + 6 * side when the byte ds:3a60h + side is set) and the dice
   state at ds:8fa2h. Writes the distance (10000 when none) and, on success, the ruin index through the two pointers. */
uint16_t w1b_select_ai_ruin(int16_t x, int16_t y, uint8_t *distance, uint8_t *site, int16_t preferred_only,
                            const uint8_t *ruins, const uint8_t *side_word, const uint8_t *seer,
                            const uint8_t *oracle, const uint8_t *alternate, const uint8_t *ranks, uint8_t *rng,
                            const uint16_t *tiles)
{
    static W1Ruin sites[W1_RUIN_COUNT];
    W1RuinPreferences preferences;
    int16_t side = (int16_t)w1b_word(side_word, 0, 0);
    int16_t dist = (int16_t)w1b_word(distance, 0, 0), found = (int16_t)w1b_word(site, 0, 0);
    uint32_t state = (uint32_t)w1b_word(rng, 0, 0) | ((uint32_t)w1b_word(rng, 0, 2) << 16);
    int16_t result;

    for (int i = 0; i < W1_RUIN_COUNT; ++i) {
        const uint8_t *record = ruins + 28 * i;
        uint16_t rx = w1b_word(record, 0, 0), ry = w1b_word(record, 0, 2);

        sites[i].x = (int16_t)rx;
        sites[i].y = (int16_t)ry;
        sites[i].type = record[0x18];
        sites[i].explored = (tiles[ry * 109 + rx] & 0x8000u) != 0;
    }
    preferences.use_alternate = alternate[side];
    for (int i = 0; i < W1_RUIN_RANKS; ++i) {
        preferences.ranked_sites[0][i] = ranks[0x3a68 - 0x3a68 + 6 * side + i];
        preferences.ranked_sites[1][i] = ranks[0x3a98 - 0x3a68 + 6 * side + i];
    }
    result = w1_select_ai_ruin(sites, &preferences, (int16_t)w1b_word(seer, 0, 0) != 0,
                               (int16_t)w1b_word(oracle, 0, 0) != 0, x, y, preferred_only != 0, &state, &dist, &found);
    w1b_put(distance, 0, 0, (uint16_t)dist);
    w1b_put(site, 0, 0, (uint16_t)found);
    w1b_put(rng, 0, 0, (uint16_t)state);
    w1b_put(rng, 0, 2, (uint16_t)(state >> 16));
    return result ? 1 : 0;
}
