#include <stdint.h>
#include "block_edition.h"
#include <stdio.h>
#include <string.h>

#include "army_pick.h"
#include "block_hooks.h"
#include "block_io.h"
#include "gameplay.h"
#include "hero_recruitment.h"
#include "hooks_r5g1.h"
#include "scenario.h"
#include "warlords1.h"

/* Block-form wrappers that prove already-rebuilt retail 2.10 functions (src/modern/warlords1/*.c) against the
   original with the shared checker. Each takes the original's arguments and DGROUP blocks, converts them to the
   modern structures, calls the modern function and writes the result back in the original byte layout. */

static uint16_t l2_word(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static void l2_put(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

/* 1888:0fe2. `ds` is the DGROUP block from 0x26d0 to 0x2aa0: the 63 name pointers at 2a1ch, the 11 suffix
   pointers at 2a06h and the strings they point to. used = the 63 flag bytes at b32eh, suffix = the word at
   ae24h, rng = the C run-time generator state at 8fa2h, out = the 40-byte name buffer at a880h. */
void w1b_suggest_hero_name(const uint8_t *ds, uint8_t *used, uint8_t *suffix, uint8_t *rng, uint8_t *out)
{
    static W1SavedGame game;
    static W1HeroRules rules;
    char name[24];
    uint32_t state = (uint32_t)l2_word(rng) | ((uint32_t)l2_word(rng + 2) << 16);
    int i;

    memset(&rules, 0, sizeof rules);
    for (i = 0; i < 63; ++i) {
        const char *text = (const char *)ds + (l2_word(ds + (0x2a1c - 0x26d0) + 2 * i) - 0x26d0);
        strncpy(rules.names[i], text, sizeof rules.names[i] - 1);
    }
    for (i = 0; i < 11; ++i) {
        const char *text = (const char *)ds + (l2_word(ds + (0x2a06 - 0x26d0) + 2 * i) - 0x26d0);
        strncpy(rules.suffixes[i], text, sizeof rules.suffixes[i] - 1);
    }
    memcpy(game.used_names, used, 63);
    game.name_suffix = (int16_t)l2_word(suffix);
    memset(name, 0, sizeof name);
    w1_suggest_hero_name(W1C_GAME_EDITION, &game, &rules, name, &state);
    memcpy(used, game.used_names, 63);
    l2_put(suffix, (uint16_t)game.name_suffix);
    l2_put(rng, (uint16_t)state);
    l2_put(rng + 2, (uint16_t)(state >> 16));
    strcpy((char *)out, name);
}

/* 1a12:0000. armies = the 24-byte records at 48f4:0 (the original's own byte layout), count = the high-water
   word at acc8h, side = the current side at 7ea6h. */
uint16_t w1b_refresh_side_movement(uint8_t *armies, const uint8_t *count, const uint8_t *side)
{
    static W1SavedGame game;
    static W1Army records[W1_ARMY_SLOTS];
    int16_t slots = (int16_t)l2_word(count);
    int16_t result;

    if (slots < 0 || slots > W1_ARMY_SLOTS)
        slots = 0;
    game.production.armies = records;
    game.production.high_water = slots;
    game.production.player = (int16_t)l2_word(side);
    memcpy(records, armies, (size_t)slots * sizeof(W1Army));
    result = w1_refresh_side_movement(W1C_GAME_EDITION, &game);
    memcpy(armies, records, (size_t)slots * sizeof(W1Army));
    return (uint16_t)result;
}

/* 39e5:2ef2 as the run-time clock: mode 0 stores the BIOS tick count (INT 1Ah AH=0, low word first) in the
   four bytes at out. */
W1C_CALLEE_HOOK(uint16_t, w1c_clock_l2b, (int16_t mode, uint8_t *out))

static uint32_t l2_read_ticks(void)
{
    uint8_t ticks[4];

    memset(ticks, 0, sizeof ticks);
    (void)W1C_CALL(w1c_clock_l2b)(0, ticks);
    return (uint32_t)l2_word(ticks) | ((uint32_t)l2_word(ticks + 2) << 16);
}

/* 1224:02eb. speed = the cached speed class word at 794h (-1 until measured). */
uint16_t w1b_measure_cpu_speed(uint8_t *speed)
{
    uint16_t value = l2_word(speed);

    if (value == 0xffffu)
        value = (uint16_t)w1_measure_cpu_speed(l2_read_ticks);
    l2_put(speed, value);
    return value;
}

/* 109f:0f9c. tiles = the map segment from offset 0x42 (the segment word is at ds:92b6h), text = the DGROUP bytes
   from 290h ("rb" at 295h, "illuria.map" at 298h). The original opens the file and reads its 156 rows of 218
   bytes through the run-time (39e5:0696, 06c2, 059a); the rows are handed to the modern loader, which swaps the
   bytes of every word and stores the 109 x 156 map. */
W1C_CALLEE_HOOK(uint16_t, w1c_fread_l2b, (uint8_t *buffer, uint16_t size, uint16_t count, uint16_t stream))

uint16_t w1b_load_illuria_map(uint8_t *tiles, const uint8_t *text)
{
    static uint16_t map[W1_MAP_WIDTH * W1_MAP_HEIGHT];
    uint8_t row[218];
    uint16_t stream = W1C_CALL(w1c_fopen_g1)((uint8_t *)text + 8, (uint8_t *)text + 5);
    FILE *copy;
    int16_t result;
    int i;

    if (!stream)
        return 0;
    copy = tmpfile();
    for (i = 0; i < W1_MAP_HEIGHT; ++i) {
        (void)W1C_CALL(w1c_fread_l2b)(row, sizeof row, 1, stream);
        fwrite(row, 1, sizeof row, copy);
    }
    rewind(copy);
    result = w1_load_illuria_map(copy, map);
    fclose(copy);
    for (i = 0; i < W1_MAP_WIDTH * W1_MAP_HEIGHT; ++i)
        l2_put(tiles + 2 * i, map[i]);
    (void)W1C_CALL(w1c_fclose_g1)(stream);
    return (uint16_t)result;
}
