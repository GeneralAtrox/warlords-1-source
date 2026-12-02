#if !defined(_WIN32) && !defined(__DOS__)
#define _POSIX_C_SOURCE 200809L
#endif
#include "scenario.h"
#include "hero_recruitment.h"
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
static W1HeroRules hero_rules;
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
    int play = argc >= 8 && strcmp(argv[5], "--first-turn") == 0;
    if (!(argc == 5 || (play && (argc == 8 || argc == 9)))) {
        fprintf(stderr, "Usage: w1new SCENARIO.DAT ILLURIA.MAP SEED NEW.SAV [--first-turn SIDE human|computer [NAME]]\n");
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
    if (loaded && play && !w1_read_hero_rules(file, &hero_rules)) {
        fclose(file);
        fprintf(stderr, "Re-import the scenario with prepare_scenario.py to include the hero tables.\n");
        return 1;
    }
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
    int side = 0, human = 0;
    if (play) {
        if (strlen(argv[6]) != 1 || argv[6][0] < '0' || argv[6][0] > '7' ||
            (strcmp(argv[7], "human") && strcmp(argv[7], "computer"))) {
            fprintf(stderr, "Choose a side from 0 to 7 and human or computer.\n");
            return 1;
        }
        side = argv[6][0] - '0';
        human = strcmp(argv[7], "human") == 0;
        if (!human && argc == 9) {
            fprintf(stderr, "The computer chooses its own hero name.\n");
            return 1;
        }
        game.diplomacy.human[side] = (int16_t)human;
    }
    uint32_t rng;
    w1_ms_srand(&rng, (uint16_t)seed);
    w1_start_new_game(edition, &game, &setup, &rng);
    if (play) {
        W1HeroOffer offer = {0};
        if (!w1_begin_first_turn(edition, &game, &hero_rules, &offer, (int16_t)side, &rng)) return 1;
        if (offer.decision == W1_HERO_NAME) {
            char entered[32];
            const char *name = argc == 9 ? argv[8] : NULL;
            if (!name) {
                printf("A hero emerges in %.20s. Name [%s]: ", game.production.cities[offer.city].name, offer.name);
                fflush(stdout);
                if (!fgets(entered, sizeof entered, stdin)) return 1;
                entered[strcspn(entered, "\r\n")] = 0;
                name = *entered ? entered : offer.name;
            }
            if (!w1_handle_hero_input(edition, &game, &hero_rules, &offer, W1_CONFIRM_HERO_NAME, name, &rng)) {
                fprintf(stderr, "The maximum hero name length is %d bytes.\n", edition == W1_DEMO_102 ? 17 : 19);
                return 1;
            }
        }
        if (offer.recruit) {
            int width = edition == W1_DEMO_102 ? 18 : 20;
            printf("Side %d recruited %s at %d,%d.\n", side,
                   (const char *)game.hero_name_bytes + width * offer.recruit->serial, offer.x, offer.y);
        }
    }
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
