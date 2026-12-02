#if !defined(_WIN32) && !defined(__DOS__)
#define _POSIX_C_SOURCE 200809L
#endif
#include "scenario.h"
#include "warlords1.h"
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#if defined(_WIN32) || defined(__DOS__)
#include <io.h>
#else
#include <unistd.h>
#endif

static W1SavedGame game;
static W1ScenarioSetup setup;
static W1Army armies[W1_ARMY_SLOTS];
static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];

static FILE *create_save(const char *path)
{
#if defined(_WIN32) || defined(__DOS__)
    int fd = _open(path, _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY, _S_IREAD | _S_IWRITE);
    if (fd < 0)
        return NULL;
    FILE *file = _fdopen(fd, "wb");
    if (!file)
        _close(fd);
#else
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0666);
    if (fd < 0)
        return NULL;
    FILE *file = fdopen(fd, "wb");
    if (!file)
        close(fd);
#endif
    if (!file)
        remove(path);
    return file;
}

int main(int argc, char **argv)
{
    if (argc != 5) {
        fprintf(stderr, "Usage: w1new SCENARIO.DAT ILLURIA.MAP SEED NEW.SAV\n");
        return 1;
    }
    char *end;
    unsigned long seed = strtoul(argv[3], &end, 10);
    if (argv[3] == end || *end || errno == ERANGE || seed > 65535UL) {
        fprintf(stderr, "Seed must be a number from 0 to 65535.\n");
        return 1;
    }
    W1Edition edition;
    game.production.armies = armies;
    game.production.tiles = tiles;
    FILE *file = fopen(argv[1], "rb");
    int loaded = w1_read_scenario_tables(file, &edition, &game, &setup);
    if (file)
        fclose(file);
    if (!loaded) {
        fprintf(stderr, "Could not load scenario tables from %s.\n", argv[1]);
        return 1;
    }
    file = fopen(argv[2], "rb");
    loaded = w1_load_illuria_map(file, tiles);
    if (file)
        fclose(file);
    if (!loaded) {
        fprintf(stderr, "Could not load the 109 by 156 map from %s.\n", argv[2]);
        return 1;
    }
    /* The retail setup screen starts with eight human sides. The demo fixes
     * side four as human and presets the opponents before creating the world. */
    if (edition == W1_DEMO_102) {
        for (int i = 0; i < 8; ++i) {
            game.diplomacy.human[i] = i == 4;
            game.difficulty[i] = 3;
        }
        game.difficulty[0] = game.difficulty[3] = 1;
        game.difficulty[1] = 0;
    }
    uint32_t rng;
    w1_ms_srand(&rng, (uint16_t)seed);
    w1_start_new_game(edition, &game, &setup, &rng);
    memcpy(game.name, "Illuria", 7);
    file = create_save(argv[4]);
    if (!file) {
        perror(argv[4]);
        return 1;
    }
    int result = w1_write_saved_game(file, edition, &game);
    if (fclose(file) != 0 || result != W1_SAVE_OK) {
        remove(argv[4]);
        fprintf(stderr, "Could not finish writing %s.\n", argv[4]);
        return 1;
    }
    printf("Created %s from the %s scenario with seed %lu.\n", argv[4],
           edition == W1_RETAIL_210 ? "retail 2.10" : "demo 1.02", seed);
    return 0;
}
