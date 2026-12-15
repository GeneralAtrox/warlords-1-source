#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "block_words.h"
#include "hooks_r5g1.h"
#include "savegame.h"

/* Block-form wrappers (retail 2.10) over the live saved-game reader and writer. The run-time's fopen, fread,
   fwrite and fclose run as original code in the DOS file model, one call per record as the original makes them;
   the live code decides the records. Buffers go through a scratch area and are not compared at the call (the
   file and the globals are). */

W1C_CALLEE_HOOK(uint16_t, w1c_fread_p3c2, (uint8_t *unused_buffer, uint16_t size, uint16_t count,
                                           uint16_t stream))
W1C_CALLEE_HOOK(uint16_t, w1c_fwrite_p3c2, (uint8_t *unused_buffer, uint16_t size, uint16_t count,
                                            uint16_t stream))

/* The DGROUP globals a save holds, by address, in four blocks: low (2088h), middle (4632h: the cities, then the
   sites), io (9dfch: the path, the city record at 9e4ch) and high (a6b8h: the slot, the names, the count). */
typedef struct {
    uint8_t *low, *middle, *io, *high;
} SaveBlocksP3c2;

static uint8_t *save_global_p3c2(const SaveBlocksP3c2 *blocks, uint16_t address)
{
    if (address >= 0xa6b8u) return blocks->high + (address - 0xa6b8u);
    if (address >= 0x9dfcu) return blocks->io + (address - 0x9dfcu);
    if (address >= 0x4632u) return blocks->middle + (address - 0x4632u);
    return blocks->low + (address - 0x2088u);
}

#define SAVED_P3C2(address, member) {address, offsetof(W1SavedGame, member), sizeof(((W1SavedGame *)0)->member)}

static const struct {
    uint16_t address;
    size_t offset, size;
} saved_fields_p3c2[] = {
    SAVED_P3C2(0x7ec6, inventory.sites), SAVED_P3C2(0x20be, production.upkeep), SAVED_P3C2(0x20ce, income),
    SAVED_P3C2(0x20ae, city_counts), SAVED_P3C2(0x20de, player_records), SAVED_P3C2(0x217e, inventory.items),
    SAVED_P3C2(0x6cc0, production.serials), SAVED_P3C2(0x2322, alive), SAVED_P3C2(0xb2e2, selected_army_offset),
    SAVED_P3C2(0xaa60, saved_word_aa60), SAVED_P3C2(0xb6d4, turn), SAVED_P3C2(0xb716, group_moves),
    SAVED_P3C2(0xcfa8, group_costs), SAVED_P3C2(0xad5e, group_count), SAVED_P3C2(0xcc88, hero_name_bytes),
    SAVED_P3C2(0x65be, inventory.hero_active), SAVED_P3C2(0xad60, view.top), SAVED_P3C2(0xb712, view.left),
    SAVED_P3C2(0xd1ca, view.bottom), SAVED_P3C2(0xb6f6, view.right), SAVED_P3C2(0xaf00, view.x),
    SAVED_P3C2(0xaf04, view.y), SAVED_P3C2(0x7e86, diplomacy.human), SAVED_P3C2(0x7ea6, production.player),
    SAVED_P3C2(0x7ea8, saved_word_7ea8), SAVED_P3C2(0xb804, diplomacy.hostility),
    SAVED_P3C2(0xcc74, diplomacy.war_target), SAVED_P3C2(0x2478, seer_used), SAVED_P3C2(0x247a, oracle_used),
    SAVED_P3C2(0x2474, surrender_offered), SAVED_P3C2(0x7e96, difficulty), SAVED_P3C2(0x2476, war_over),
    SAVED_P3C2(0x208e, observe), SAVED_P3C2(0x209e, enhance), SAVED_P3C2(0xb32e, used_names),
    SAVED_P3C2(0xae24, name_suffix), SAVED_P3C2(0x2088, intense_combat)
};

enum { FIELD_COUNT_P3C2 = sizeof(saved_fields_p3c2) / sizeof(saved_fields_p3c2[0]) };

/* The live state over the DOS globals: the army segment and the map (its words at +42h) in place. */
static void load_state_p3c2(W1SavedGame *state, const SaveBlocksP3c2 *blocks, uint8_t *armies, uint8_t *tiles)
{
    memset(state, 0, sizeof *state);
    state->production.armies = (W1Army *)armies;
    state->production.tiles = (uint16_t *)tiles;
    state->production.high_water = (int16_t)w1b_word(blocks->high, 0xa6b8u, 0xacc8u);
    memcpy(state->production.cities, blocks->middle, sizeof state->production.cities);
    for (int i = 0; i < FIELD_COUNT_P3C2; ++i)
        memcpy((uint8_t *)state + saved_fields_p3c2[i].offset, save_global_p3c2(blocks, saved_fields_p3c2[i].address),
               saved_fields_p3c2[i].size);
}

static void store_state_p3c2(const W1SavedGame *state, const SaveBlocksP3c2 *blocks)
{
    w1b_put(blocks->high, 0xa6b8u, 0xacc8u, (uint16_t)state->production.high_water);
    memcpy(blocks->middle, state->production.cities, sizeof state->production.cities);
    for (int i = 0; i < FIELD_COUNT_P3C2; ++i)
        memcpy(save_global_p3c2(blocks, saved_fields_p3c2[i].address),
               (const uint8_t *)state + saved_fields_p3c2[i].offset, saved_fields_p3c2[i].size);
}

typedef struct {
    const SaveBlocksP3c2 *blocks;
    uint16_t stream;
    int cities, field; /* city records and fields moved so far */
} SaveStreamP3c2;

/* Where the original keeps a record: a city's 26 bytes at ds:9e4c, a field in its global (both after the
   cities), else the scratch (the name, version, count, armies and map words go through a stack local). */
static uint8_t *save_place_p3c2(SaveStreamP3c2 *file, size_t size, uint8_t *scratch)
{
    if (size == 26 && file->cities < W1_CITY_COUNT) {
        ++file->cities;
        return save_global_p3c2(file->blocks, 0x9e4cu);
    }
    if (file->cities == W1_CITY_COUNT && file->field < FIELD_COUNT_P3C2)
        return save_global_p3c2(file->blocks, saved_fields_p3c2[file->field++].address);
    return scratch;
}

static int save_read_p3c2(void *context, void *item, size_t size)
{
    SaveStreamP3c2 *file = context;
    uint8_t scratch[32];
    uint8_t *place = save_place_p3c2(file, size, scratch);
    uint16_t count = W1C_CALL(w1c_fread_p3c2)(place, (uint16_t)size, 1, file->stream);
    memcpy(item, place, size);
    return count == 1;
}

static int save_write_p3c2(void *context, const void *item, size_t size)
{
    SaveStreamP3c2 *file = context;
    uint8_t scratch[32];
    uint8_t *place = save_place_p3c2(file, size, scratch);
    memmove(place, item, size);
    return W1C_CALL(w1c_fwrite_p3c2)(place, (uint16_t)size, 1, file->stream) != 0;
}

/* 109f:01a5 read_saved_game. fopen(ds:9dfc, "rb" at ds:028f): none returns 0. The live reader takes the name,
   the version (not 2000: fclose, 2), the count to ds:acc8, the armies (all 2000 first marked empty), the map, the
   80 city records and the fields; fclose, 1. */
uint16_t w1b_read_saved_game(uint8_t *armies, uint8_t *tiles, uint8_t *low, uint8_t *middle, uint8_t *io,
                             uint8_t *high, uint8_t *mode)
{
    SaveBlocksP3c2 blocks = {low, middle, io, high};
    SaveStreamP3c2 file = {NULL, 0, 0, 0};
    W1SaveReader reader = {save_read_p3c2, NULL};
    W1SavedGame state;
    int16_t result;

    file.stream = W1C_CALL(w1c_fopen_g1)(io, mode);
    if (!file.stream) return 0;
    file.blocks = &blocks;
    reader.context = &file;
    load_state_p3c2(&state, &blocks, armies, tiles);
    result = w1_read_saved_game_from(&reader, W1_RETAIL_210, &state);
    if (result == W1_SAVE_OK) store_state_p3c2(&state, &blocks);
    (void)W1C_CALL(w1c_fclose_g1)(file.stream);
    return (uint16_t)result;
}

/* 109f:07b4 write_saved_game. fopen(ds:9dfc, "wb" at ds:0292): none returns 0. The live writer offers the
   selected slot's name (ds:a6da + 16 * [a6b8h]), version 2000, the count at ds:acc8 and the records; any
   failed write makes the result 0. fclose. */
uint16_t w1b_write_saved_game(uint8_t *armies, uint8_t *tiles, uint8_t *low, uint8_t *middle, uint8_t *io,
                              uint8_t *high, uint8_t *mode)
{
    SaveBlocksP3c2 blocks = {low, middle, io, high};
    SaveStreamP3c2 file = {NULL, 0, 0, 0};
    W1SaveWriter writer = {save_write_p3c2, NULL};
    W1SavedGame state;
    uint16_t slot = w1b_word(high, 0xa6b8u, 0xa6b8u);
    int16_t result;

    file.stream = W1C_CALL(w1c_fopen_g1)(io, mode);
    if (!file.stream) return 0;
    file.blocks = &blocks;
    writer.context = &file;
    load_state_p3c2(&state, &blocks, armies, tiles);
    memcpy(state.name, save_global_p3c2(&blocks, (uint16_t)(0xa6dau + 16u * slot)), sizeof state.name);
    result = w1_write_saved_game_to(&writer, W1_RETAIL_210, &state);
    (void)W1C_CALL(w1c_fclose_g1)(file.stream);
    return result == W1_SAVE_OK;
}
