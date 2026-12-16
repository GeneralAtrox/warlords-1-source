#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "computer/strategy.h"
#include "inventory.h"
#include "savegame.h"
#include "seer_advice.h"

/* Wrappers for the object-list users (retail 2.10). The original's object list is three DGROUP globals:
   the count at ds:a86ah, the ids at ds:a97ah (50 words) and the name pointers at ds:ae34h (50 words). Items
   are 30-byte records at ds:217eh and sites 28-byte records at ds:7ecah, the layout W1ItemRecord and
   W1SiteRecord already have. A name pointer points at its record's start. */

#define ITEMS_AT W1C_ADDR(0x217eu, 0x187au)
#define SITES_AT W1C_ADDR(0x7ecau, 0x739cu)
#define ARMY_ROOM 8u /* army records the spec's far block holds */

static int16_t l3_word(const uint8_t *p)
{
    return (int16_t)(uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static void l3_put(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

/* Write the modern list back as the original's three globals. Only the first `count` entries are written, as
   the original does. A name pointer is turned into the offset of the record it points into. */
static void write_list(const W1Inventory *world, uint8_t *count, uint8_t *ids, uint8_t *names)
{
    const W1ObjectList *list = &world->list;
    if (list->count < 0)
        return; /* The list was never rebuilt: the original leaves its globals as they were. */
    l3_put(count, (uint16_t)list->count);
    for (int i = 0; i < list->count; ++i) {
        const char *name = list->names[i];
        uint16_t address;
        if (name >= (const char *)world->items && name < (const char *)(world->items + W1_MAGIC_ITEMS))
            address = (uint16_t)(ITEMS_AT + (uint16_t)(name - (const char *)world->items));
        else if (name >= (const char *)world->sites && name < (const char *)(world->sites + W1_RUIN_COUNT))
            address = (uint16_t)(SITES_AT + (uint16_t)(((name - (const char *)world->sites) / 28) * 28));
        else
            address = 0xffff;
        l3_put(ids + i * 2, (uint16_t)list->ids[i]);
        l3_put(names + i * 2, address);
    }
}

/* 23cd:0bdc. hero = the far pointer arguments: offset and segment. The original finds the hero as the army
   record at that offset in the far data segment (emulated segment 38f4h) among the first `count`. */
int16_t w1b_hero_strength_item_bonus(uint16_t offset, uint16_t segment, const uint8_t *count_word,
                                     const uint8_t *armies, const uint8_t *items, uint8_t *list_count,
                                     uint8_t *ids, uint8_t *names)
{
    static W1Inventory world;
    int16_t count = l3_word(count_word);
    const W1Army *pool = (const W1Army *)armies;
    const W1Army *hero = NULL;
    memcpy(world.items, items, sizeof world.items);
    world.list.count = -1;
    if (segment == W1C_ARMY_SEG && offset % 24u == 0 && offset / 24u < ARMY_ROOM)
        hero = &pool[offset / 24u];
    int16_t bonus = w1_hero_strength_item_bonus(&world, pool, count, hero);
    write_list(&world, list_count, ids, names);
    return bonus;
}

/* 27ed:19d8. cities = the 100-byte records at ds:4632h; defenses = the table at offset 0 of the segment in
   ds:9366h; heroes = the table at offset 16h of the segment in ds:9368h; classes = the movement words at
   ds:4376h. The original's count is a near word. */
int16_t w1b_city_region_strength(int16_t city, uint8_t *count, int16_t include_defense, const uint8_t *cities,
                                 const uint8_t *count_word, const uint8_t *armies, const uint8_t *items,
                                 const uint8_t *defenses, const uint8_t *heroes, const uint8_t *classes,
                                 uint8_t *list_count, uint8_t *ids, uint8_t *names)
{
    static W1Inventory world;
    static W1City records[W1_CITY_COUNT];
    static int8_t levels[W1_CITY_COUNT];
    int16_t movement[16], defense_bonus[16], hero_bonus[16], total = l3_word(count);
    const uint8_t *source = cities + city * 100;
    memcpy(world.items, items, sizeof world.items);
    world.list.count = -1;
    records[city].x = l3_word(source);
    records[city].y = l3_word(source + 2);
    records[city].owner = source[25];
    levels[city] = (int8_t)source[24];
    for (int i = 0; i < 16; ++i) {
        movement[i] = l3_word(classes + i * 2);
        defense_bonus[i] = l3_word(defenses + i * 2);
        hero_bonus[i] = l3_word(heroes + 0x16 + i * 2);
    }
    W1StrategyMap map = {records, levels, (W1Army *)(uintptr_t)armies, l3_word(count_word), movement,
                         defense_bonus, hero_bonus, &world};
    int16_t strength = w1_city_region_strength(&map, city, &total, include_defense);
    l3_put(count, (uint16_t)total);
    write_list(&world, list_count, ids, names);
    return strength;
}

/* 307e:0f34. The modern function takes the advice dialog already in its question mode, as the button that
   reaches the original does. The original also stores dialog mode 2 at ds:b32ch. */
int16_t w1b_list_advice_sites(const uint8_t *sites, uint8_t *mode, uint8_t *list_count, uint8_t *ids,
                              uint8_t *names)
{
    static W1SavedGame game;
    W1PlayerOrders orders;
    W1SeerAdvice advice;
    memset(&orders, 0, sizeof orders);
    memset(&advice, 0, sizeof advice);
    memcpy(game.inventory.sites, sites, sizeof game.inventory.sites);
    orders.game = &game;
    advice.mode = W1_ADVICE_QUESTION;
    int16_t result = (int16_t)w1_list_advice_sites(&orders, &advice);
    write_list(&game.inventory, list_count, ids, names);
    l3_put(mode, (uint16_t)advice.mode);
    return result;
}
