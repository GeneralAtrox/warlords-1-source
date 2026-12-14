#include <stdint.h>
#include <string.h>

#include "army.h"
#include "block_words.h"
#include "production.h"

/* Block-form wrappers (lane 4B, retail 2.10) over the live city production functions. The city table at ds:4632h
   has 100-byte records matching W1ProductionCity; the serial table is ds:6cc0h (ten words a city), the upkeep
   table ds:20beh, the port offsets are the 13 x words then 13 y words behind the segment word ds:9392h, the army
   pool (2000 records of 24 bytes, W1Army) is behind Ghidra segment 48f4h and the tile map behind 409dh (map words
   start at offset 42h, 109 a row of 0dah bytes). The side in turn is the word ds:7ea6h. */

#define ARMY_SEGMENT_P3C8 0x38f4u

_Static_assert(sizeof(W1ProductionCity) == 100, "city record");
_Static_assert(sizeof(W1Army) == 24, "army record");

static W1Production world_p3c8;

static void load_world_p3c8(const uint8_t *cities, const uint8_t *serials, const uint8_t *upkeep,
                            const uint8_t *ports, uint8_t *tiles, uint8_t *armies, const uint8_t *high_water,
                            const uint8_t *side)
{
    W1Production *world = &world_p3c8;

    memcpy(world->cities, cities, sizeof world->cities);
    memcpy(world->serials, serials, sizeof world->serials);
    memcpy(world->upkeep, upkeep, sizeof world->upkeep);
    memcpy(world->port_dx, ports, sizeof world->port_dx);
    memcpy(world->port_dy, ports + 0x1a, sizeof world->port_dy);
    world->armies = (W1Army *)(void *)armies;
    world->tiles = (uint16_t *)(void *)(tiles + 0x42);
    world->high_water = (int16_t)w1b_word(high_water, 0, 0);
    world->player = (int16_t)w1b_word(side, 0, 0);
}

/* 2f0e:1010. Builds the unit of a city's production: the first free army slot (2b32:027c in the original) takes
   the city's statistics, the serial, the upkeep and either the tile or the vector marker; a port unit moves to its
   dock tile first. Returns the army's far pointer, or null when the pool is full. */
uint32_t w1b_produce_city_unit(int16_t index, int16_t x, int16_t y, int16_t vector_city, uint8_t *cities,
                               uint8_t *serials, uint8_t *upkeep, const uint8_t *ports, uint8_t *tiles,
                               uint8_t *armies, uint8_t *high_water, const uint8_t *side)
{
    W1Production *world = &world_p3c8;
    W1Army *unit;

    load_world_p3c8(cities, serials, upkeep, ports, tiles, armies, high_water, side);
    unit = w1_produce_city_unit(world, index, x, y, vector_city);
    memcpy(cities, world->cities, sizeof world->cities);
    memcpy(serials, world->serials, sizeof world->serials);
    memcpy(upkeep, world->upkeep, sizeof world->upkeep);
    w1b_put(high_water, 0, 0, (uint16_t)world->high_water);
    if (!unit) return 0;
    return ((uint32_t)ARMY_SEGMENT_P3C8 << 16) | (uint16_t)((unit - world->armies) * 24);
}
