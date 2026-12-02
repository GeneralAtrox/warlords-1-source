#include "game_board.h"

int main(int argc, char **argv)
{
    static W1GameBoard board;
    int result;
    if (argc != 4) {
        fprintf(stderr, "Usage: warlords SCENARIO.DAT PICTURE_DIRECTORY GAME.SAV\n");
        return 1;
    }
    if (!w1_open_board(&board, argv[1], argv[2], argv[3]))
        return 1;
    result = w1_run_board_window(&board);
    w1_close_board(&board);
    return result ? 0 : 1;
}
