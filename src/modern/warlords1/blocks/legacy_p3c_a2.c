#include <stddef.h>
#include <stdint.h>
#include "block_edition.h"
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
    if (address >= W1C_ADDR(0xa6b8u, 0x99c8u)) return blocks->high + (address - W1C_ADDR(0xa6b8u, 0x99c8u));
    if (address >= W1C_ADDR(0x9dfcu, 0x92c2u)) return blocks->io + (address - W1C_ADDR(0x9dfcu, 0x92c2u));
    if (address >= W1C_ADDR(0x4632u, 0x3a90u)) return blocks->middle + (address - W1C_ADDR(0x4632u, 0x3a90u));
    return blocks->low + (address - W1C_ADDR(0x2088u, 0x17aau));
}

#define SAVED_P3C2(address, member) {address, offsetof(W1SavedGame, member), sizeof(((W1SavedGame *)0)->member)}

static const struct {
    uint16_t address;
    size_t offset, size;
} saved_fields_p3c2[] = {
    SAVED_P3C2(W1C_ADDR(0x7ec6, 0x7398), inventory.sites), SAVED_P3C2(W1C_ADDR(0x20be, 0x17ba), production.upkeep), SAVED_P3C2(W1C_ADDR(0x20ce, 0x17ca), income),
    SAVED_P3C2(W1C_ADDR(0x20ae, 0x17aa), city_counts), SAVED_P3C2(W1C_ADDR(0x20de, 0x17da), player_records), SAVED_P3C2(W1C_ADDR(0x217e, 0x187a), inventory.items),
    SAVED_P3C2(W1C_ADDR(0x6cc0, 0x612a), production.serials), SAVED_P3C2(W1C_ADDR(0x2322, 0x1a1e), alive), SAVED_P3C2(W1C_ADDR(0xb2e2, 0xa56a), selected_army_offset),
    SAVED_P3C2(W1C_ADDR(0xaa60, 0x9d52), saved_word_aa60), SAVED_P3C2(W1C_ADDR(0xb6d4, 0xa8f6), turn), SAVED_P3C2(W1C_ADDR(0xb716, 0xa944), group_moves),
    SAVED_P3C2(W1C_ADDR(0xcfa8, 0xc184), group_costs), SAVED_P3C2(W1C_ADDR(0xad5e, 0x9ffc), group_count), {W1C_ADDR(0xcc88, 0xbeb4), offsetof(W1SavedGame, hero_name_bytes), W1C_ADDR(800, 720)},
    SAVED_P3C2(W1C_ADDR(0x65be, 0x5a28), inventory.hero_active), SAVED_P3C2(W1C_ADDR(0xad60, 0x9ffe), view.top), SAVED_P3C2(W1C_ADDR(0xb712, 0xa940), view.left),
    SAVED_P3C2(W1C_ADDR(0xd1ca, 0xc3a8), view.bottom), SAVED_P3C2(W1C_ADDR(0xb6f6, 0xa920), view.right), SAVED_P3C2(W1C_ADDR(0xaf00, 0xa194), view.x),
    SAVED_P3C2(W1C_ADDR(0xaf04, 0xa198), view.y), SAVED_P3C2(W1C_ADDR(0x7e86, 0x7358), diplomacy.human), SAVED_P3C2(W1C_ADDR(0x7ea6, 0x7378), production.player),
    SAVED_P3C2(W1C_ADDR(0x7ea8, 0x737a), saved_word_7ea8), SAVED_P3C2(W1C_ADDR(0xb804, 0xaa2e), diplomacy.hostility),
    SAVED_P3C2(W1C_ADDR(0xcc74, 0xbea0), diplomacy.war_target), SAVED_P3C2(W1C_ADDR(0x2478, 0x1b72), seer_used), SAVED_P3C2(W1C_ADDR(0x247a, 0x1b74), oracle_used),
    SAVED_P3C2(W1C_ADDR(0x2474, 0x1b6e), surrender_offered), SAVED_P3C2(W1C_ADDR(0x7e96, 0x7368), difficulty), SAVED_P3C2(W1C_ADDR(0x2476, 0x1b70), war_over),
#ifndef W1C_DEMO_102
    SAVED_P3C2(0x208e, observe), SAVED_P3C2(0x209e, enhance), SAVED_P3C2(0xb32e, used_names),
    SAVED_P3C2(0xae24, name_suffix), SAVED_P3C2(0x2088, intense_combat)
#endif
};

enum { FIELD_COUNT_P3C2 = sizeof(saved_fields_p3c2) / sizeof(saved_fields_p3c2[0]) };

/* The live state over the DOS globals: the army segment and the map (its words at +42h) in place. */
static void load_state_p3c2(W1SavedGame *state, const SaveBlocksP3c2 *blocks, uint8_t *armies, uint8_t *tiles)
{
    memset(state, 0, sizeof *state);
    state->production.armies = (W1Army *)armies;
    state->production.tiles = (uint16_t *)tiles;
    state->production.high_water = (int16_t)w1b_word(blocks->high, W1C_ADDR(0xa6b8u, 0x99c8u), W1C_ADDR(0xacc8u, 0x9f6au));
    memcpy(state->production.cities, blocks->middle, sizeof state->production.cities);
    for (int i = 0; i < FIELD_COUNT_P3C2; ++i)
        memcpy((uint8_t *)state + saved_fields_p3c2[i].offset, save_global_p3c2(blocks, saved_fields_p3c2[i].address),
               saved_fields_p3c2[i].size);
}

static void store_state_p3c2(const W1SavedGame *state, const SaveBlocksP3c2 *blocks)
{
    w1b_put(blocks->high, W1C_ADDR(0xa6b8u, 0x99c8u), W1C_ADDR(0xacc8u, 0x9f6au), (uint16_t)state->production.high_water);
    memcpy(blocks->middle, state->production.cities, sizeof state->production.cities);
    for (int i = 0; i < FIELD_COUNT_P3C2; ++i)
        memcpy(save_global_p3c2(blocks, saved_fields_p3c2[i].address),
               (const uint8_t *)state + saved_fields_p3c2[i].offset, saved_fields_p3c2[i].size);
}

typedef struct {
    const SaveBlocksP3c2 *blocks;
    uint16_t stream;
    int cities, field, words; /* city records and fields moved so far */
} SaveStreamP3c2;

/* Where the original keeps a record: a city's 26 bytes at ds:9e4c, a field in its global (both after the
   cities), else the scratch (the name, version, count, armies and map words go through a stack local). */
static uint8_t *save_place_p3c2(SaveStreamP3c2 *file, size_t size, uint8_t *scratch)
{
    /* Demo uses 24 bytes for both armies and cities. The map words separate the two runs. */
    if (size == 2) ++file->words;
    if (size == W1C_ADDR(26, 24) && file->words > 2 && file->cities < W1_CITY_COUNT) {
        ++file->cities;
        return save_global_p3c2(file->blocks, W1C_ADDR(0x9e4cu, 0x9312u));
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
    SaveStreamP3c2 file = {0};
    W1SaveReader reader = {save_read_p3c2, NULL};
    W1SavedGame state;
    int16_t result;

    file.stream = W1C_CALL(w1c_fopen_g1)(io, mode);
    if (!file.stream) return 0;
    file.blocks = &blocks;
    reader.context = &file;
    load_state_p3c2(&state, &blocks, armies, tiles);
    result = w1_read_saved_game_from(&reader, W1C_GAME_EDITION, &state);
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
    SaveStreamP3c2 file = {0};
    W1SaveWriter writer = {save_write_p3c2, NULL};
    W1SavedGame state;
    uint16_t slot = w1b_word(high, W1C_ADDR(0xa6b8u, 0x99c8u), W1C_ADDR(0xa6b8u, 0x99c8u));
    int16_t result;

    file.stream = W1C_CALL(w1c_fopen_g1)(io, mode);
    if (!file.stream) return 0;
    file.blocks = &blocks;
    writer.context = &file;
    load_state_p3c2(&state, &blocks, armies, tiles);
    memcpy(state.name, save_global_p3c2(&blocks, (uint16_t)(W1C_ADDR(0xa6dau, 0x99dau) + 16u * slot)), sizeof state.name);
    result = w1_write_saved_game_to(&writer, W1C_GAME_EDITION, &state);
    (void)W1C_CALL(w1c_fclose_g1)(file.stream);
    return result == W1_SAVE_OK;
}
