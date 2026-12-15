#if !defined(_WIN32) && !defined(__DOS__)
#define _POSIX_C_SOURCE 200809L
#endif
#include "savegame.h"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#include <fcntl.h>
#include <sys/stat.h>
#if defined(_WIN32) || defined(__DOS__)
#include <io.h>
#else
#include <unistd.h>
#endif
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

const char *w1_save_slot_filename(unsigned index)
{
    static const char names[W1_SAVE_SLOT_COUNT][9] = {
        "war1.sav", "war2.sav", "war3.sav", "war4.sav",
        "war5.sav", "war6.sav", "war7.sav", "war8.sav"
    };
    return index < W1_SAVE_SLOT_COUNT ? names[index] : NULL;
}

void w1_refresh_save_controls(W1SaveControls *controls, W1Edition edition, int mode,
                              const W1SaveSlot slots[W1_SAVE_SLOT_COUNT])
{
    int selected = controls->selected;
    int saving = mode == 1;
    if (selected < 0 || selected >= W1_SAVE_SLOT_COUNT || (!saving && !slots[selected].occupied))
        controls->selected = -1;
    controls->enabled_rows = 0;
    for (unsigned i = 0; i < W1_SAVE_SLOT_COUNT; ++i) {
        if (saving || (slots[i].occupied && (edition == W1_DEMO_102 || slots[i].compatible)))
            controls->enabled_rows |= 1u << i;
    }
    controls->action_button = saving ? 0x21 : 0x22;
    controls->action_enabled = controls->selected >= 0;
    controls->button32_enabled = mode != 2;
}

void w1_scan_saved_game_slots(W1Edition edition, W1SaveSlot slots[W1_SAVE_SLOT_COUNT])
{
    for (int index = W1_SAVE_SLOT_COUNT - 1; index >= 0; --index) {
        W1SaveSlot *slot = &slots[index];
        FILE *file = fopen(w1_save_slot_filename(index), "rb");
        slot->occupied = file != NULL;
        if (!file) {
            slot->compatible = 0;
            strcpy(slot->label, "not used");
            continue;
        }
        char label[17];
        size_t bytes = fread(label, 1, 16, file);
        label[bytes] = '\0';
        strcpy(slot->label, label);
        if (edition == W1_DEMO_102) {
            slot->compatible = 1;
        } else if (bytes == 16) {
            int low = fgetc(file);
            int high = fgetc(file);
            if (low == 0xd0 && high == 0x07)
                slot->compatible = 1;
        }
        fclose(file);
    }
}

int16_t w1_load_saved_game(const char *path, W1Edition edition, W1SavedGame *state)
{
    FILE *file = fopen(path, "rb");
    if (!file)
        return W1_SAVE_ERROR;
    int16_t result = w1_read_saved_game(file, edition, state);
    fclose(file);
    return result;
}

int w1_write_new_save(const char *path, W1Edition edition, const W1SavedGame *state)
{
    FILE *file;
    int result;
#if defined(_WIN32) || defined(__DOS__)
    int fd = _open(path, _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY, _S_IREAD | _S_IWRITE);
#else
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0666);
#endif
    if (fd < 0) {
        perror(path);
        return 0;
    }
#if defined(_WIN32) || defined(__DOS__)
    file = _fdopen(fd, "wb");
    if (!file)
        _close(fd);
#else
    file = fdopen(fd, "wb");
    if (!file)
        close(fd);
#endif
    if (file) {
        result = w1_write_saved_game(file, edition, state);
        if (fclose(file) == 0 && result == W1_SAVE_OK)
            return 1;
    }
    remove(path);
    fprintf(stderr, "Could not finish writing %s.\n", path);
    return 0;
}

/* Stage the complete slot before replacing an existing game. All three names
 * are in the same directory and are valid DOS 8.3 names. */
int w1_write_save_slot(unsigned index, W1Edition edition, const W1SavedGame *state)
{
    const char *path = w1_save_slot_filename(index);
    char temporary[] = "war1.tmp", backup[] = "war1.bak";
    if (!path) return 0;
    temporary[3] = backup[3] = path[3];
    if (!w1_write_new_save(temporary, edition, state)) return 0;
#ifdef _WIN32
    if (MoveFileExA(temporary, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return 1;
#else
    if (!rename(temporary, path)) return 1;
#ifdef __DOS__
    /* DOS rename cannot replace an existing file. Preserve it until the new
     * file is in place. DOS also refuses to overwrite an existing backup. */
    if (!rename(path, backup)) {
        if (!rename(temporary, path)) {
            remove(backup);
            return 1;
        }
        if (rename(backup, path))
            fprintf(stderr, "Previous save is in %s.\n", backup);
    }
#endif
#endif
    remove(temporary);
    return 0;
}

/* Both targets use the little-endian DOS record layout. Keep its sizes and offsets
 * checked beside the I/O code, including the gaps omitted from a saved city. */
typedef char ArmyRecordSize[sizeof(W1Army) == 24 ? 1 : -1];
typedef char CityRecordLayout[sizeof(W1ProductionCity) == 100 &&
    offsetof(W1ProductionCity, defense) == 24 && offsetof(W1ProductionCity, unit_type) == 76 &&
    offsetof(W1ProductionCity, reserved82) == 82 && offsetof(W1ProductionCity, vector_enabled) == 84 ? 1 : -1];
typedef char InventoryRecordSizes[sizeof(W1ItemRecord) == 30 && sizeof(W1SiteRecord) == 28 ? 1 : -1];
typedef char PlayerRecordLayout[sizeof(W1SavedPlayer) == 20 && offsetof(W1SavedPlayer, gold) == 2 ? 1 : -1];

typedef struct {
    size_t offset, retail_bytes, demo_bytes;
} SaveField;

#define FIELD(member) {offsetof(W1SavedGame, member), sizeof(((W1SavedGame *)0)->member), sizeof(((W1SavedGame *)0)->member)}
#define RETAIL(member) {offsetof(W1SavedGame, member), sizeof(((W1SavedGame *)0)->member), 0}

static const SaveField fields[] = {
    FIELD(inventory.sites), FIELD(production.upkeep), FIELD(income), FIELD(city_counts),
    FIELD(player_records), FIELD(inventory.items), FIELD(production.serials), FIELD(alive),
    FIELD(selected_army_offset), FIELD(saved_word_aa60), FIELD(turn), FIELD(group_moves),
    FIELD(group_costs), FIELD(group_count), {offsetof(W1SavedGame, hero_name_bytes), 800, 720},
    FIELD(inventory.hero_active), FIELD(view.top), FIELD(view.left), FIELD(view.bottom),
    FIELD(view.right), FIELD(view.x), FIELD(view.y), FIELD(diplomacy.human),
    FIELD(production.player), FIELD(saved_word_7ea8), FIELD(diplomacy.hostility),
    FIELD(diplomacy.war_target), FIELD(seer_used), FIELD(oracle_used), FIELD(surrender_offered),
    FIELD(difficulty), FIELD(war_over), RETAIL(observe), RETAIL(enhance), RETAIL(used_names),
    RETAIL(name_suffix), RETAIL(intense_combat)
};

static size_t tile_bytes(void)
{
    return (size_t)W1_MAP_WIDTH * W1_MAP_HEIGHT * sizeof(uint16_t);
}

static int file_read(void *context, void *item, size_t size)
{
    return fread(item, size, 1, (FILE *)context) == 1;
}

static int file_write(void *context, const void *item, size_t size)
{
    return fwrite(item, size, 1, (FILE *)context) == 1;
}

static int read_item(const W1SaveReader *reader, void *item, size_t size)
{
    return !size || reader->read(reader->context, item, size);
}

/* The retail game reads and writes one record at a time: an army, a map word, a city's
 * saved fields gathered in one record (2, 6, 16 and, in retail, 2 bytes), then each field. */
static int read_payload(const W1SaveReader *reader, W1Edition edition, W1SavedGame *state)
{
    W1Production *world = &state->production;
    size_t record_bytes = edition == W1_RETAIL_210 ? 26 : 24;
    for (int i = 0; i < world->high_water; ++i)
        if (!read_item(reader, &world->armies[i], sizeof(W1Army)))
            return 0;
    for (size_t i = 0; i < tile_bytes() / sizeof(uint16_t); ++i)
        if (!read_item(reader, &world->tiles[i], sizeof(uint16_t)))
            return 0;
    for (int i = world->high_water; i < W1_ARMY_SLOTS; ++i) {
        world->armies[i].x = world->armies[i].y = -1;
        world->armies[i].owner = -1;
    }
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        unsigned char *city = (unsigned char *)&world->cities[i], record[26];
        if (!read_item(reader, record, record_bytes))
            return 0;
        memcpy(city + 24, record, 2);
        memcpy(city + 76, record + 2, 6);
        memcpy(city + 84, record + 8, 16);
        if (edition == W1_RETAIL_210)
            memcpy(city + 82, record + 24, 2);
    }
    for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i) {
        size_t bytes = edition == W1_RETAIL_210 ? fields[i].retail_bytes : fields[i].demo_bytes;
        if (!read_item(reader, (unsigned char *)state + fields[i].offset, bytes))
            return 0;
    }
    return 1;
}

static int16_t read_save(const W1SaveReader *reader, W1Edition edition, W1SavedGame *state, int require_player)
{
    char name[16];
    uint16_t version, count;
    if (!state || !state->production.armies || !state->production.tiles ||
        !read_item(reader, name, sizeof(name)))
        return W1_SAVE_ERROR;
    if (edition == W1_RETAIL_210) {
        if (!read_item(reader, &version, sizeof(version)))
            return W1_SAVE_ERROR;
        if (version != 2000)
            return W1_SAVE_WRONG_VERSION;
    }
    if (!read_item(reader, &count, sizeof(count)) || count > W1_ARMY_SLOTS)
        return W1_SAVE_ERROR;

    /* The whole save can exceed a 16-bit segment. Stage each large array
     * separately so an incomplete read can't partially replace a running game. */
    W1SavedGame *loaded = malloc(sizeof(*loaded));
    size_t army_bytes = (size_t)W1_ARMY_SLOTS * sizeof(W1Army);
    W1Army *armies = malloc(army_bytes);
    uint16_t *tiles = malloc(tile_bytes());
    int16_t result = W1_SAVE_ERROR;
    int can_stage = loaded && armies && tiles;
    if (can_stage) {
        *loaded = *state;
        memcpy(loaded->name, name, sizeof(name));
        memcpy(armies, state->production.armies, army_bytes);
        loaded->production.armies = armies;
        loaded->production.tiles = tiles;
        loaded->production.high_water = (int16_t)count;
        if (read_payload(reader, edition, loaded) && (!require_player || (unsigned)loaded->production.player < 8)) {
            memcpy(state->production.armies, armies, army_bytes);
            memcpy(state->production.tiles, tiles, tile_bytes());
            loaded->production.armies = state->production.armies;
            loaded->production.tiles = state->production.tiles;
            *state = *loaded;
            result = W1_SAVE_OK;
        }
    }
    free(tiles);
    free(armies);
    free(loaded);
#ifdef __DOS__
    /* Keep the running campaign recoverable when the resident artwork leaves
     * insufficient conventional memory for another map and army pool. */
    if (!can_stage) {
        FILE *backup = tmpfile();
        if (backup && fwrite(state, 1, sizeof(*state), backup) == sizeof(*state) &&
            fwrite(state->production.armies, 1, army_bytes, backup) == army_bytes &&
            fwrite(state->production.tiles, 1, tile_bytes(), backup) == tile_bytes() &&
            !fseek(backup, 0L, SEEK_SET)) {
            state->production.high_water = (int16_t)count;
            if (read_payload(reader, edition, state) && (!require_player || (unsigned)state->production.player < 8)) {
                memcpy(state->name, name, sizeof(name));
                result = W1_SAVE_OK;
            } else {
                if (fread(state, 1, sizeof(*state), backup) != sizeof(*state) ||
                    fread(state->production.armies, 1, army_bytes, backup) != army_bytes ||
                    fread(state->production.tiles, 1, tile_bytes(), backup) != tile_bytes())
                    fprintf(stderr, "Could not restore campaign from temporary file.\n");
            }
        }
        if (backup) fclose(backup);
    }
#endif
    return result;
}

int16_t w1_read_saved_game_from(const W1SaveReader *reader, W1Edition edition, W1SavedGame *state)
{
    return read_save(reader, edition, state, 0);
}

int16_t w1_read_saved_game(FILE *file, W1Edition edition, W1SavedGame *state)
{
    W1SaveReader reader = {file_read, NULL};
    reader.context = file;
    return file ? read_save(&reader, edition, state, 0) : W1_SAVE_ERROR;
}

int16_t w1_load_campaign_slot(unsigned slot, W1Edition edition, W1SavedGame *state)
{
    const char *path = w1_save_slot_filename(slot);
    FILE *file = path ? fopen(path, "rb") : NULL;
    W1SaveReader reader = {file_read, NULL};
    if (!file) return W1_SAVE_ERROR;
    reader.context = file;
    int16_t result = read_save(&reader, edition, state, 1);
    fclose(file);
    return result;
}

/* Like the retail game, a failed write does not stop the rest: every record is offered. */
static int write_item(const W1SaveWriter *writer, const void *item, size_t size, int ok)
{
    return (!size || writer->write(writer->context, item, size)) && ok;
}

int16_t w1_write_saved_game_to(const W1SaveWriter *writer, W1Edition edition, const W1SavedGame *state)
{
    uint16_t version = 2000;
    size_t record_bytes = edition == W1_RETAIL_210 ? 26 : 24;
    int ok = 1;
    if (!state)
        return W1_SAVE_ERROR;
    const W1Production *world = &state->production;
    if (world->high_water < 0 || world->high_water > W1_ARMY_SLOTS || !world->armies || !world->tiles)
        return W1_SAVE_ERROR;
    ok = write_item(writer, state->name, sizeof(state->name), ok);
    if (edition == W1_RETAIL_210)
        ok = write_item(writer, &version, sizeof(version), ok);
    ok = write_item(writer, &world->high_water, sizeof(world->high_water), ok);
    for (int i = 0; i < world->high_water; ++i)
        ok = write_item(writer, &world->armies[i], sizeof(W1Army), ok);
    for (size_t i = 0; i < tile_bytes() / sizeof(uint16_t); ++i)
        ok = write_item(writer, &world->tiles[i], sizeof(uint16_t), ok);
    for (int i = 0; i < W1_CITY_COUNT; ++i) {
        const unsigned char *city = (const unsigned char *)&world->cities[i];
        unsigned char record[26];
        memcpy(record, city + 24, 2);
        memcpy(record + 2, city + 76, 6);
        memcpy(record + 8, city + 84, 16);
        memcpy(record + 24, city + 82, 2);
        ok = write_item(writer, record, record_bytes, ok);
    }
    for (size_t i = 0; i < sizeof(fields) / sizeof(fields[0]); ++i) {
        size_t bytes = edition == W1_RETAIL_210 ? fields[i].retail_bytes : fields[i].demo_bytes;
        ok = write_item(writer, (const unsigned char *)state + fields[i].offset, bytes, ok);
    }
    return ok ? W1_SAVE_OK : W1_SAVE_ERROR;
}

int16_t w1_write_saved_game(FILE *file, W1Edition edition, const W1SavedGame *state)
{
    W1SaveWriter writer = {file_write, NULL};
    writer.context = file;
    if (!file || w1_write_saved_game_to(&writer, edition, state) != W1_SAVE_OK)
        return W1_SAVE_ERROR;
    return fflush(file) == 0 ? W1_SAVE_OK : W1_SAVE_ERROR;
}
