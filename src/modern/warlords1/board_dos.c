#include "game_board.h"
#include <conio.h>
#include <dos.h>
#include <i86.h>
#include <io.h>
#include <string.h>

static uint32_t bios_ticks(void)
{
    return *(const volatile uint32_t __far *)MK_FP(0x40, 0x6c);
}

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

static unsigned mouse_call(unsigned function, unsigned x, unsigned y, union REGS *regs)
{
    regs->w.ax = function;
    regs->w.cx = x;
    regs->w.dx = y;
    int86(0x33, regs, regs);
    return regs->w.ax;
}

static unsigned shift_keys(void)
{
    union REGS regs;
    regs.h.ah = 2;
    int86(0x16, &regs, &regs);
    return regs.h.al;
}

static int board_key(W1GameBoard *board, int key)
{
    static const unsigned direction[9] = {5, 4, 3, 6, 8, 2, 7, 0, 1};
    if (key == 0 || key == 0xe0) {
        key = getch();
        if (key == 0x12) return w1_board_end_turn(board); /* Alt+E */
        if (w1_board_prompt_active()) return 0;
        if (key == 67 || key == 68) w1_board_answer(board, key == 67 ? 0x143 : 0x144);
        else if (key == 71) w1_center_on_capital(board);
        else if (key == 72) w1_board_direction(board, 0);
        else if (key == 73) w1_board_direction(board, 1);
        else if (key == 77) w1_board_direction(board, 2);
        else if (key == 81) w1_board_direction(board, 3);
        else if (key == 80) w1_board_direction(board, 4);
        else if (key == 79) w1_board_direction(board, 5);
        else if (key == 75) w1_board_direction(board, 6);
        else return 0;
    } else if (w1_board_prompt_active()) {
        return w1_board_answer(board, (unsigned)key);
    } else if (key == 13 || key == '5') {
        w1_board_select_focus(board, (shift_keys() & 3) != 0);
    } else if (key >= '1' && key <= '9') {
        w1_board_direction(board, direction[key - '1']);
    } else {
        return w1_board_answer(board, (unsigned)key);
    }
    return 1;
}

int w1_run_board_window(W1GameBoard *board)
{
    int i, key, changed, interactive = isatty(0), mouse = 0;
    unsigned buttons = 0;
    const volatile unsigned long __far *ticks = MK_FP(0x40, 0x6c);
    unsigned long last_tick;
    union REGS regs;
    regs.h.ah = 0x0f;
    int86(0x10, &regs, &regs);
    unsigned char previous = regs.h.al;
    w1_calibrate_board_pick(board, bios_ticks);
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
    if (interactive && _dos_getvect(0x33) && mouse_call(0, 0, 0, &regs)) {
        board->mouse_present = mouse = 1;
        mouse_call(7, 0, 639, &regs);
        mouse_call(8, 0, 199, &regs);
        mouse_call(1, 0, 0, &regs);
    }
    last_tick = *ticks;
    for (;;) {
        changed = 0;
        if (!interactive || kbhit()) {
            key = getch();
            if ((key == 27 && !w1_board_menu_active()) || key == EOF) break;
            board->pick.ticks = *ticks;
            unsigned modifiers = shift_keys();
            board->pick.alt_down = (modifiers & 8) != 0;
            board->shift_down = (modifiers & 3) != 0;
            if (mouse) {
                mouse_call(3, 0, 0, &regs);
                board->pointer_x = regs.w.cx;
                board->pointer_y = regs.w.dx;
            }
            changed = board_key(board, key);
        }
        if (mouse) {
            unsigned current, pressed;
            mouse_call(3, 0, 0, &regs);
            current = regs.w.bx;
            pressed = current & ~buttons;
            buttons = current;
            if (pressed & 2) {
                w1_board_deselect(board);
                changed = 1;
            } else if (pressed & 1) {
                unsigned modifiers = shift_keys();
                board->pick.ticks = *ticks;
                changed |= w1_board_click(board, regs.w.cx, regs.w.dx, (modifiers & 8) != 0,
                                          (modifiers & 3) != 0);
            }
        }
        if (board->finished) break;
        if (changed) last_tick = *ticks;
        if (*ticks - last_tick >= 4) {
            last_tick = *ticks;
            changed |= w1_board_observe_turn(board) || w1_board_animate_selection(board);
        }
        if (changed) {
            if (mouse) mouse_call(2, 0, 0, &regs);
            display_frame(board);
            if (mouse) mouse_call(1, 0, 0, &regs);
        } else if (interactive) {
            delay(10);
        }
    }
    if (mouse) mouse_call(2, 0, 0, &regs);
    video_mode(previous);
    return 1;
}
