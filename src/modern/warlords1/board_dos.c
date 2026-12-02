#include "game_board.h"
#include <conio.h>
#include <i86.h>
#include <string.h>

static void video_mode(unsigned char mode)
{
    union REGS regs;
    regs.h.ah = 0;
    regs.h.al = mode;
    int86(0x10, &regs, &regs);
}

static void display_frame(W1GameBoard *board)
{
    int plane;
    for (plane = 0; plane < 4; ++plane) {
        outp(0x3c4, 2);
        outp(0x3c5, 1 << plane);
        _fmemcpy(MK_FP(0xa000, 0), board->frame.planes[plane], 16000);
    }
    outp(0x3c5, 15);
}

int w1_run_board_window(W1GameBoard *board)
{
    int i, key;
    union REGS regs;
    regs.h.ah = 0x0f;
    int86(0x10, &regs, &regs);
    unsigned char previous = regs.h.al;
    video_mode(0x0e);
    for (i = 0; i < 16; ++i) {
        unsigned index = i < 8 ? i : i + 8;
        W1VgaColor color = board->palette[index];
        regs.w.ax = 0x1010;
        regs.w.bx = index;
        regs.h.dh = color.red;
        regs.h.ch = color.green;
        regs.h.cl = color.blue;
        int86(0x10, &regs, &regs);
    }
    display_frame(board);
    for (;;) {
        key = getch();
        if (key == 27)
            break;
        if (key != 0 && key != 0xe0)
            continue;
        key = getch();
        if (key == 71)
            w1_center_on_capital(board);
        else if (key == 75 || key == 77 || key == 72 || key == 80)
            w1_center_board(board, board->focus_x + (key == 77) - (key == 75),
                            board->focus_y + (key == 80) - (key == 72));
        else
            continue;
        display_frame(board);
    }
    video_mode(previous);
    return 1;
}
