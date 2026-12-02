#include "savegame.h"
#include <string.h>

static W1SavedGame state;
static W1Army armies[W1_ARMY_SLOTS];
static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];

int main(void)
{
    state.production.armies = armies;
    state.production.tiles = tiles;
    for (int i = 0; i <= 1; ++i) {
        W1Edition edition = i == 0 ? W1_RETAIL_210 : W1_DEMO_102;
        FILE *file = tmpfile();
        if (!file)
            return 1;
        strcpy(state.name, "Save test");
        for (int j = 0; j < W1_ARMY_SLOTS; ++j)
            armies[j].owner = 6;
        state.production.high_water = W1_ARMY_SLOTS;
        state.production.cities[6].reserved82 = 75;
        state.production.cities[6].remaining = 4;
        tiles[109 * 156 - 1] = 0x49af;
        state.turn = 25;
        if (w1_write_saved_game(file, edition, &state) != W1_SAVE_OK)
            return 2;
        rewind(file);
        state.production.cities[6].x = 12;
        state.production.cities[6].reserved82 = 88;
        state.turn = 20;
        tiles[109 * 156 - 1] = 17;
        if (w1_read_saved_game(file, edition, &state) != W1_SAVE_OK || state.turn != 25 ||
            tiles[109 * 156 - 1] != 0x49af || state.production.cities[6].x != 12 ||
            state.production.cities[6].reserved82 != (i == 0 ? 75 : 88) ||
            state.production.high_water != W1_ARMY_SLOTS || armies[1999].owner != 6)
            return 3;
        fclose(file);
    }
    FILE *short_file = tmpfile();
    if (!short_file || fwrite("Incomplete save.", 1, 16, short_file) != 16)
        return 4;
    fputc(0xd0, short_file);
    fputc(0x07, short_file);
    fputc(1, short_file);
    fputc(0, short_file);
    rewind(short_file);
    if (w1_read_saved_game(short_file, W1_RETAIL_210, &state) != W1_SAVE_ERROR ||
        state.turn != 25 || armies[1999].owner != 6 || state.production.high_water != 2000)
        return 5;
    if (fseek(short_file, 16L, SEEK_SET) != 0 || fputc(0xd1, short_file) == EOF)
        return 6;
    rewind(short_file);
    if (w1_read_saved_game(short_file, W1_RETAIL_210, &state) != W1_SAVE_WRONG_VERSION ||
        state.turn != 25 || armies[1999].owner != 6)
        return 7;
    rewind(short_file);
    /* The demo reads the same word (2001) as an army count. */
    if (w1_read_saved_game(short_file, W1_DEMO_102, &state) != W1_SAVE_ERROR ||
        state.production.high_water != 2000 || armies[1999].owner != 6)
        return 8;
    fclose(short_file);
    return 0;
}
