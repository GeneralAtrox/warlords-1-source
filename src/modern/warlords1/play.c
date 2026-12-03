#include "game_board.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

int main(int argc, char **argv)
{
    static W1GameBoard board;
    int result;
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
    const char *save = argc >= 4 && strcmp(argv[3], "--load-menu") != 0 ? argv[3] : NULL;
    if (argc == 3 && w1_slot_input_redirected()) save = "--select-slot";
    if (!w1_open_board(&board, argv[1], argv[2], save, seed))
        return board.finished ? 0 : 1;
    result = w1_run_board_window(&board);
    if (result && argc == 5 && !board.finished)
        result = w1_save_board_copy(argv[4]);
    w1_close_board(&board);
    return result ? 0 : 1;
}
