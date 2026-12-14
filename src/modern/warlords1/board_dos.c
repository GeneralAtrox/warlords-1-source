#include "game_board.h"
#include "war_report.h"
#include "alert_sound.h"
#include <conio.h>
#include <dos.h>
#include <i86.h>
#include <io.h>
#include <string.h>

static void (__interrupt __far *previous_timer)(void);
static volatile unsigned alert_ticks;

static void stop_alert(void)
{
    outp(0x61, inp(0x61) & ~3);
    outp(0x43, 0xb6);
    outp(0x42, 255);
    outp(0x42, 255);
}

static void __interrupt __far tick_alert(void)
{
    if (alert_ticks && --alert_ticks == 0) stop_alert();
    _chain_intr(previous_timer);
}

static void start_alert(void)
{
    _disable();
    outp(0x43, 0xb6);
    outp(0x42, W1_ALERT_DIVISOR & 255);
    outp(0x42, W1_ALERT_DIVISOR >> 8);
    outp(0x61, inp(0x61) | 3);
    alert_ticks = W1_ALERT_TICKS;
    _enable();
}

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

static uint16_t w1_select_ega_write_plane(unsigned plane)
{
    uint16_t reg = (uint16_t)((1u << plane) * 256u + 2u);
    outpw(0x3c4, reg);
    return reg;
}

static void display_frame(const W1GameBoard *board)
{
    int plane;
    for (plane = 0; plane < 4; ++plane) {
        w1_select_ega_write_plane(plane);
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

static void present_observed_frame(const W1GameBoard *board, void *unused)
{
    union REGS regs;
    (void)unused;
    if (w1_take_board_alert()) start_alert();
    if (board->mouse_present) mouse_call(2, 0, 0, &regs);
    display_frame(board);
    if (board->mouse_present) mouse_call(1, 0, 0, &regs);
}

void w1_present_focus_step(W1GameBoard *board)
{
    if (!board->present) return;
    board->present(board, board->display);
    for (int i = 0; i < 2; ++i) {
        while (!(inp(0x3da) & 8)) {}
        while (inp(0x3da) & 8) {}
    }
}

static int poll_battle_input(void *context)
{
    const W1GameBoard *board = context;
    if (kbhit()) {
        int key = getch();
        if (key == 0 || key == 0xe0) getch();
        return 1;
    }
    if (board->mouse_present) {
        union REGS regs;
        unsigned *buttons = board->display;
        mouse_call(3,0,0,&regs);
        unsigned pressed = regs.w.bx & ~*buttons;
        *buttons = regs.w.bx;
        if (pressed) return 1;
    }
    delay(5);
    return 0;
}

static void wait_battle_message(const W1GameBoard *board, int16_t ticks)
{
    w1_wait_for_input_or_timeout(ticks,bios_ticks,poll_battle_input,NULL,(void *)board);
}

static int board_key(W1GameBoard *board, int key)
{
    static const unsigned direction[9] = {5, 4, 3, 6, 8, 2, 7, 0, 1};
    if (key == 0 || key == 0xe0) {
        key = getch();
        if (key == 0x1f || key == 0x26) return w1_board_answer(board, 0x100u + key);
        if (w1_board_naming_hero() || w1_board_uses_dialog_focus())
            return w1_board_answer(board, 0x100u + key);
        if (key >= 0x3f && key <= 0x42) return w1_board_answer(board, 0x100u + key);
        if ((key == 0x32 || key == 0x18 || key == 0x2f || key == 0x1e || key == 0x22 ||
             key == 0x2e || key == 0x13 || key == 0x23 || key == 0x14) && !w1_board_prompt_active())
            return w1_board_answer(board, 0x100u + key);
        if (key == 0x12) return w1_board_end_turn(board); /* Alt+E */
        if (key == 67) return w1_board_answer(board, 0x143); /* F9 */
        if (key == 71 || key == 73 || key == 79 || key == 81)
            return w1_board_answer(board, 0x100u + key);
        if (w1_board_prompt_active()) return 0;
        if (key == 68) w1_board_answer(board, 0x144);
        else if (key == 72) w1_board_direction(board, 0);
        else if (key == 77) w1_board_direction(board, 2);
        else if (key == 80) w1_board_direction(board, 4);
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

int w1_slot_input_redirected(void)
{
    return !isatty(0);
}

int w1_run_board_window(W1GameBoard *board)
{
    int i, key, changed, interactive = isatty(0), mouse = 0, pointer_hidden = 0;
    unsigned buttons = 0;
    const volatile unsigned long __far *ticks = MK_FP(0x40, 0x6c);
    unsigned long last_tick;
    union REGS regs;
    regs.h.ah = 0x0f;
    int86(0x10, &regs, &regs);
    unsigned char previous = regs.h.al;
    w1_calibrate_board_pick(board, bios_ticks);
    video_mode(0x0e);
    for (i = 15; i >= 0; --i) {
        unsigned index = i < 8 ? i : i + 8;
        w1_set_vga_dac_color(index, board->palette[index]);
    }
    display_frame(board);
    if (interactive && _dos_getvect(0x33) && mouse_call(0, 0, 0, &regs)) {
        board->mouse_present = mouse = 1;
        mouse_call(7, 0, 639, &regs);
        mouse_call(8, 0, 199, &regs);
        mouse_call(1, 0, 0, &regs);
    }
    previous_timer = _dos_getvect(0x1c);
    _dos_setvect(0x1c, tick_alert);
    board->present = present_observed_frame;
    board->display = &buttons;
    if (interactive) board->wait_message = wait_battle_message;
    last_tick = *ticks;
    for (;;) {
        changed = 0;
        if (!interactive || kbhit()) {
            key = getch();
            if ((key == 27 && !board->picker && !w1_board_naming_hero() && !w1_board_menu_active()) || key == EOF) break;
            board->pick.ticks = *ticks;
            unsigned modifiers = shift_keys();
            board->pick.alt_down = (modifiers & 8) != 0;
            board->shift_down = (modifiers & 3) != 0;
            if (mouse) {
                mouse_call(3, 0, 0, &regs);
                board->pointer_x = regs.w.cx;
                board->pointer_y = regs.w.dx;
            }
            if (board->picker) {
                if (key == 0 || key == 0xe0) key = 0x100 + getch();
                w1_picker_key(board, key);
                changed = 1;
            } else changed = board_key(board, key);
        }
        if (mouse) {
            unsigned current, pressed, released;
            mouse_call(3, 0, 0, &regs);
            current = regs.w.bx;
            pressed = current & ~buttons;
            released = buttons & ~current;
            buttons = current;
            if (board->picker) {
                if (pressed & 1) {
                    w1_picker_click(board, regs.w.cx, regs.w.dx);
                    changed = 1;
                }
            } else if (w1_board_menu_pointer(board, regs.w.cx, regs.w.dx,
                       (released & 3) ? W1_MENU_RELEASE : (pressed & 7) ? W1_MENU_PRESS : W1_MENU_MOVE)) {
                changed = 1;
            } else if (pressed & 7) {
                unsigned modifiers = shift_keys();
                board->pick.ticks = *ticks;
                changed |= w1_board_click(board, regs.w.cx, regs.w.dx, current & 7,
                                          (modifiers & 8) != 0, (modifiers & 3) != 0);
            }
        }
        if (w1_take_board_alert()) start_alert();
        if (board->finished) break;
        if (changed) last_tick = *ticks;
        if (!board->picker && *ticks - last_tick >= 4) {
            changed |= w1_board_observe_turn(board) || w1_board_animate_selection(board);
            last_tick = *ticks; /* A full tick before the next computer side. */
        }
        /* Scripted input: computer sides move before the next key is read. */
        while (!interactive && !board->picker && w1_board_computer_turn_active() && w1_board_observe_turn(board))
            changed = 1;
        if (mouse && pointer_hidden != w1_board_computer_turn_active()) {
            pointer_hidden ^= 1; /* 17F0:04C6 hides the pointer while the computer sides move. */
            mouse_call(pointer_hidden ? 2 : 1, 0, 0, &regs);
        }
        if (changed) {
            if (mouse) mouse_call(2, 0, 0, &regs);
            display_frame(board);
            if (mouse) mouse_call(1, 0, 0, &regs);
        } else if (interactive) {
            delay(10);
        }
    }
    _dos_setvect(0x1c, previous_timer);
    if (alert_ticks) stop_alert();
    alert_ticks = 0;
    if (mouse) mouse_call(2, 0, 0, &regs);
    video_mode(previous);
    return 1;
}
