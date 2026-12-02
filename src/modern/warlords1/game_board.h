#ifndef WARLORDS1_GAME_BOARD_H
#define WARLORDS1_GAME_BOARD_H

#include "palette.h"
#include "picture.h"

typedef struct {
    W1Picture frame;
    W1VgaColor palette[24];
    int focus_x, focus_y;
} W1GameBoard;

/* Load local assets and a save. The desktop and DOS frontends share the
 * same map and composition code. Only one DOS game is active at a time. */
int w1_open_board(W1GameBoard *board, const char *tables, const char *pictures, const char *save);
void w1_center_board(W1GameBoard *board, int x, int y);
void w1_center_on_capital(W1GameBoard *board);
void w1_close_board(W1GameBoard *board);
int w1_run_board_window(W1GameBoard *board);

#endif
