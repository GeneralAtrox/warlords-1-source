#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "army.h"
#include "block_io.h"
#include "block_words.h"
#include "city_reinforcements.h"
#include "gameplay.h"
#include "production.h"
#include "stack_report.h"

/* Block-form wrappers (legacy list 2g, retail 2.10) over already-rebuilt modern army, stack and AI-target
   helpers. The army records (24 bytes) match W1Army; the segment words ds:9370h (find, sort) hold the load-image
   word 38f4h of the army segment (Ghidra 48f4h), which is also the segment of every far pointer these routines
   return or store. The city table at ds:4632h has 100-byte records matching W1ProductionCity. */

#define ARMY_SEGMENT W1C_ARMY_SEG

_Static_assert(sizeof(W1Army) == 24, "army record");
_Static_assert(sizeof(W1ProductionCity) == 100, "city record");

/* A far pointer to army `army` in the pool starting at `base`, as DX:AX. */
static uint32_t far_army(const W1Army *base, const W1Army *army)
{
    if (!army) {
        return 0;
    }
    return ((uint32_t)ARMY_SEGMENT << 16) | (uint16_t)((army - base) * 24);
}

/* 2b32:0008. Every army at (x, y), highest slot first, goes into the eight far pointers at ds:af36h (the table is
   cleared first); *count is the total; the result is the first (highest-slot) army found, or null. */
uint32_t w1b_find_army(int16_t x, int16_t y, uint8_t *count, uint8_t *group, const uint8_t *high_water,
                       const uint8_t *armies)
{
    const W1Army *pool = (const W1Army *)(const void *)armies;
    const W1Army *found[8];
    int16_t total = (int16_t)w1b_word(count, 0, 0);
    const W1Army *first = w1_find_army(pool, (int16_t)w1b_word(high_water, 0, 0), x, y, found, &total);
    int i;

    w1b_put(count, 0, 0, (uint16_t)total);
    for (i = 0; i < 8; ++i) {
        w1b_put(group, 0, (uint16_t)(4 * i), (uint16_t)(found[i] ? (found[i] - pool) * 24 : 0));
        w1b_put(group, 0, (uint16_t)(4 * i + 2), found[i] ? ARMY_SEGMENT : 0);
    }
    return far_army(pool, first);
}

/* 2b32:0102. Last army found on (x, y) (DX:AX both hold its offset); with none, the tile's occupied bit 0800h in
   the map segment (word rows of 109, words start at offset 42h) is cleared. */
uint32_t w1b_refresh_tile_occupancy(int16_t x, int16_t y, const uint8_t *high_water, const uint8_t *armies,
                                    uint8_t *tiles)
{
    return w1_refresh_tile_occupancy((uint16_t *)(void *)(tiles + 0x42), (const W1Army *)(const void *)armies,
                                     (int16_t)w1b_word(high_water, 0, 0), x, y);
}

/* 2b32:01a2. The same for the position of the army record the far pointer names. */
uint32_t w1b_refresh_army_tile_occupancy(const uint8_t *army, const uint8_t *high_water, const uint8_t *armies,
                                         uint8_t *tiles)
{
    return w1_refresh_army_tile_occupancy((uint16_t *)(void *)(tiles + 0x42), (const W1Army *)(const void *)armies,
                                          (int16_t)w1b_word(high_water, 0, 0), (const W1Army *)(const void *)army);
}

/* 2b32:027c. First free slot (owner -1) of the 2000: owned by the side byte at ds:7ea6h, flag 1, destination -1;
   the high-water word grows to cover it. Returns its far pointer, or null when full. */
uint32_t w1b_allocate_army_slot(uint8_t *armies, uint8_t *high_water, const uint8_t *side)
{
    W1Army *pool = (W1Army *)(void *)armies;
    int16_t water = (int16_t)w1b_word(high_water, 0, 0);
    W1Army *unit = w1_allocate_army_slot(pool, &water, (int8_t)side[0]);

    w1b_put(high_water, 0, 0, (uint16_t)water);
    return far_army(pool, unit);
}

/* 2b32:0eea. Sort the eight-word slot table by descending unit type; the entries counted are those not -1. */
void w1b_sort_stack_rows(uint8_t *slots, const uint8_t *armies)
{
    int16_t rows[8];
    int count = 0;
    int i;

    for (i = 0; i < 8; ++i) {
        rows[i] = (int16_t)w1b_word(slots, 0, (uint16_t)(2 * i));
        if (rows[i] != -1) {
            ++count;
        }
    }
    sort_stack_rows((const W1Army *)(const void *)armies, rows, count);
    for (i = 0; i < 8; ++i) {
        w1b_put(slots, 0, (uint16_t)(2 * i), (uint16_t)rows[i]);
    }
}

/* 29b2:0500. Nearest city to (x, y) that is not owned by side 15, with the island rule (cities 2, 6 and 10 for
   points in the north-west corner, the rest otherwise). The city table is ds:4632h, 100-byte records. */
int16_t w1b_nearest_ai_target_city(int16_t x, int16_t y, const uint8_t *cities)
{
    W1City list[80];
    int i;

    for (i = 0; i < 80; ++i) {
        list[i].x = (int16_t)w1b_word(cities, 0, (uint16_t)(100 * i));
        list[i].y = (int16_t)w1b_word(cities, 0, (uint16_t)(100 * i + 2));
        list[i].owner = cities[100 * i + 0x19];
    }
    return w1_nearest_ai_target_city(W1C_GAME_EDITION, list, 0, x, y);
}

/* 29b2:14e8. Does city `city` have a unit available with strength 4 or more, not of movement class 3, whose
   class equals the class of the unit index stored in the second preferred-unit word of city `other`? */
uint16_t w1b_capable_roster_pref(int16_t city, int16_t other, const uint8_t *cities, const uint8_t *movement)
{
    W1ProductionCity record;
    int16_t classes[16];
    int16_t preferred;

    memcpy(&record, cities + 100 * city, sizeof record);
    memcpy(classes, movement, sizeof classes);
    preferred = (int16_t)w1b_word(cities, 0, (uint16_t)(100 * other + 0x5e));
    return (uint16_t)capable_roster(&record, classes, classes[preferred]);
}
