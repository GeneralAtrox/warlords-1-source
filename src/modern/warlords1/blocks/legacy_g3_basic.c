#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "cities.h"
#include "graphics/picture.h"
#include "hooks_group2.h"
#include "warlords1.h"
#include "army_dispatch.h"

/* Block-form wrappers that prove already-rebuilt retail 2.10 functions (src/modern/warlords1/*.c) against the
   original. Each takes the original's arguments and DGROUP blocks, converts them to the modern structures,
   calls the modern function and writes the result back in the original's byte layout. */

static int16_t l3_word(const uint8_t *p)
{
    return (int16_t)(uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static void l3_put(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

/* 3552:02e2. screen = the width and height words at ds:acd4h; rect = the 8-byte rectangle at ds:a4feh that
   the original's set_rectangle_bounds (3435:0020) fills. */
void w1b_position_dialog(uint8_t placement, int16_t width, int16_t height, const uint8_t *screen, uint8_t *rect)
{
    W1Rectangle where;
    w1_position_dialog(&where, l3_word(screen), l3_word(screen + 2), width, height, placement);
    W1C_CALL(w1c_set_rectangle_bounds_g2)((uint64_t *)rect, (uint16_t)where.x, (uint16_t)where.y,
                                          (uint16_t)where.width, (uint16_t)where.height);
}

/* 27ed:1720. cities = the 100-byte records at ds:4632h; tiles = the map segment from offset 0x42 (the C
   array starts at that offset); classes = the 128 terrain class words at ds:3934h. */
int16_t w1b_is_city_razed(int16_t city, const uint8_t *cities, const uint8_t *tiles, const uint8_t *classes)
{
    W1City record;
    int16_t terrain[128];
    const uint8_t *source = cities + city * 100;
    record.x = l3_word(source);
    record.y = l3_word(source + 2);
    record.owner = source[25];
    for (int i = 0; i < 128; ++i)
        terrain[i] = l3_word(classes + i * 2);
    return w1_is_city_razed(&record, (const uint16_t *)tiles, terrain);
}

/* 29b2:000c. links = the six-word link rows at ds:3f8ah, 12 bytes a city. */
int16_t w1b_list_city_neighbors(int16_t city, int16_t unused, uint8_t *neighbors, uint8_t *count,
                                const uint8_t *links)
{
    int16_t row[W1_CITY_LINKS], found[W1_CITY_LINKS], total = 0;
    (void)unused;
    for (int i = 0; i < W1_CITY_LINKS; ++i) {
        row[i] = l3_word(links + city * 12 + i * 2);
        found[i] = l3_word(neighbors + i * 2);
    }
    int16_t result = w1_list_city_neighbors(row, found, &total);
    for (int i = 0; i < W1_CITY_LINKS; ++i)
        l3_put(neighbors + i * 2, (uint16_t)found[i]);
    l3_put(count, (uint16_t)total);
    return result;
}

/* 1698:0002. enabled = the Observe word; pointer = the menu text pointer at ds:1cc0h; texts = the two strings
   at ds:1c9eh (" Observe Off", then " Observe On "), whose offsets the original stores. */
void w1b_toggle_observe(uint8_t *enabled, uint8_t *pointer, const uint8_t *texts)
{
    int16_t flag = l3_word(enabled);
    const char *shown = w1_toggle_observe(&flag);
    l3_put(enabled, (uint16_t)flag);
    if (strcmp(shown, (const char *)texts) == 0)
        l3_put(pointer, W1C_ADDR(0x1c9e, 0x1446));
    else if (strcmp(shown, (const char *)texts + 13) == 0)
        l3_put(pointer, W1C_ADDR(0x1cab, 0x1453));
    else
        l3_put(pointer, 0xffff);
}
