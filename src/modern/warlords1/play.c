#include "game_board.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include "launch_win32.h"

/* A double-click finds the game, then opens the title as the original does. */
static int launch_without_arguments(void)
{
    static W1GameBoard board;
    static char tables[520], pictures[520];
    int result;
    if (!w1_launch_switches.headless) w1_open_launch_log();
    if (!w1_prepare_launch(tables, pictures, sizeof tables)) {
        w1_report_launch_failure("Warlords could not find or read your copy of the game.");
        return 1;
    }
    uint16_t seed = w1_launch_switches.have_seed ? w1_launch_switches.seed : (uint16_t)time(NULL);
    if (!w1_open_board(&board, tables, pictures, NULL, seed)) {
        if (board.finished) return 0;
        w1_report_launch_failure("Warlords could not start.");
        return 1;
    }
    result = (w1_launch_switches.ai_only && w1_launch_switches.headless)
                 ? w1_run_board_ai_headless(&board)
                 : w1_run_board_window(&board);
    w1_close_board(&board);
    return result ? 0 : 1;
}
#endif

int main(int argc, char **argv)
{
    static W1GameBoard board;
    int result;
#ifdef _WIN32
    if (argc == 1) return launch_without_arguments();
    w1_attach_parent_console();
    /* SCENARIO.DAT PICTURE_DIRECTORY starts the developer form; anything else is read as
     * the original's switches (1260:0053), and with no switch matched the original prints
     * its help and stops (1260:0141). */
    FILE *tables = argc >= 3 ? fopen(argv[1], "rb") : NULL;
    if (tables) fclose(tables);
    else {
        if (!w1_parse_launch_switches(argc, argv, &w1_launch_switches)) {
            for (int i = 0; i < 6; ++i) printf("%s\n", w1_launch_help[i]);
            return 1;
        }
        return launch_without_arguments();
    }
#endif
    uint16_t seed = (uint16_t)time(NULL);
    if (argc >= 5 && strcmp(argv[argc - 2], "--seed") == 0) {
        char *end;
        const char *digits = argv[argc - 1];
        unsigned long value;
        errno = 0;
        value = strtoul(digits, &end, 10);
        if (*digits < '0' || *digits > '9' || *end || errno == ERANGE || value > 65535UL) {
            fprintf(stderr, "The session seed must be a number from 0 to 65535.\n");
            return 1;
        }
        seed = (uint16_t)value;
        argc -= 2;
    }
    if (argc < 3 || argc > 5) {
        fprintf(stderr, "Usage: warlords SCENARIO.DAT PICTURE_DIRECTORY [GAME.SAV|--load-menu|--select-slot [NEW.SAV]] [--seed N]\n");
        return 1;
    }
    /* Without a save, Windows opens the original title and setup screens.
     * DOS keeps the slot picker until its display can change palettes. */
    const char *save = argc >= 4 ? argv[3] : NULL;
#ifdef __DOS__
    if (!save) save = "--load-menu";
#endif
    if (argc == 3 && w1_slot_input_redirected()) save = "--select-slot";
    if (!w1_open_board(&board, argv[1], argv[2], save, seed))
        return board.finished ? 0 : 1;
    result = w1_run_board_window(&board);
    if (result && argc == 5 && !board.finished)
        result = w1_save_board_copy(argv[4]);
    w1_close_board(&board);
    return result ? 0 : 1;
}
