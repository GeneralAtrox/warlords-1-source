#ifndef WARLORDS1_GAME_BOARD_H
#define WARLORDS1_GAME_BOARD_H

#include "palette.h"
#include "army_pick.h"
#include "picture.h"

typedef struct W1SlotPicker W1SlotPicker;

typedef struct W1GameBoard {
    W1SlotPicker *picker;
    W1Picture frame;
    W1VgaColor palette[24];
    int focus_x, focus_y, finished;
    int pointer_x, pointer_y, mouse_present, shift_down;
    W1PickTiming pick;
    void (*present)(const struct W1GameBoard *, void *);
    void *display;
    void (*wait_message)(const struct W1GameBoard *, int16_t ticks);
} W1GameBoard;

/* Load local assets and a save. The desktop and DOS frontends share the
 * same map and composition code. Only one DOS game is active at a time. */
int w1_open_board(W1GameBoard *board, const char *tables, const char *pictures, const char *save,
                  uint16_t session_seed);
void w1_present_focus_step(W1GameBoard *board);
void w1_center_board(W1GameBoard *board, int x, int y);
void w1_center_on_capital(W1GameBoard *board);
void w1_board_direction(W1GameBoard *board, int direction);
void w1_board_select_focus(W1GameBoard *board, int whole_stack);
void w1_calibrate_board_pick(W1GameBoard *board, W1ReadTicks read_ticks);
int w1_board_click_strategic_map(W1GameBoard *board, int pixel_x, int pixel_y);
int w1_board_click(W1GameBoard *board, int pixel_x, int pixel_y,
                   unsigned buttons, int alt_down, int inspect);
enum W1MenuPointerEvent { W1_MENU_PRESS, W1_MENU_MOVE, W1_MENU_RELEASE, W1_MENU_CANCEL };
int w1_board_menu_pointer(W1GameBoard *board, int x, int y, enum W1MenuPointerEvent event);
void w1_board_deselect(W1GameBoard *board);
int w1_board_animate_selection(W1GameBoard *board);
int w1_board_observe_turn(W1GameBoard *board);
int w1_board_end_turn(W1GameBoard *board);
/* Computer sides are moving: the pointer is hidden and only Esc and Ctrl+F are read. */
int w1_board_computer_turn_active(void);
int w1_take_board_alert(void);
/* A sampled effect waiting to play (W1Sound), or -1; and the folder of its file. */
int w1_take_board_sound(void);
const char *w1_board_sound_folder(void);
/* 1 while sound is on (Alt+M, or the original's s switch at start). */
int w1_board_sound_on(void);
int w1_board_naming_hero(void);
int w1_board_showing_vector_arrival(void);
int w1_board_uses_dialog_focus(void);
int w1_board_prompt_active(void);
int w1_board_menu_active(void);
int w1_board_answer(W1GameBoard *board, unsigned key);
int w1_save_board_copy(const char *path);
void w1_close_board(W1GameBoard *board);
int w1_slot_input_redirected(void);
int w1_picker_is_saving(const W1GameBoard *board);
void w1_picker_key(W1GameBoard *board, unsigned key);
void w1_picker_click(W1GameBoard *board, int x, int y);
int w1_run_board_window(W1GameBoard *board);
int w1_run_board_ai_headless(W1GameBoard *board);

/* The original's command-line switches (1260:0004, jump table at 1260:010A). */
typedef struct {
    int ega;          /* e: EGA pictures and colours (accepted; the Windows build always shows VGA) */
    int mouse_off;    /* x: the pointer is not used; keyboard only */
    int sound_off;    /* s: the sound flag DS:208C starts off */
    int low_memory;   /* l: DS:2472, the first human turn warns of low memory mode */
    int war_resident; /* w: DS:246E, WAR.SJH stays loaded (every sample stays loaded here) */
    int extra_tough;  /* t: DS:2470, every computer side starts with Enhance (DS:209E) on */
    int ai_only;      /* --ai-only: hands-free 8-AI spectator / auto-test mode */
    int ai_turns;     /* --ai-turns N: stop cleanly after N turns in --ai-only mode (0 = until victory) */
    int headless;     /* --headless: drive the live board loop without opening a window */
    int have_seed;    /* --seed N: explicit session RNG seed */
    uint16_t seed;
} W1LaunchSwitches;
extern W1LaunchSwitches w1_launch_switches;
/* Read each argument as the original does: leading '-' and '/' skipped, only the first letter,
 * any case; v is accepted and does nothing. Returns how many arguments matched a switch. */
int w1_parse_launch_switches(int argc, char **argv, W1LaunchSwitches *switches);
/* The original's help lines (DS:07BE..0858), printed when no argument matched. */
extern const char *const w1_launch_help[6];

#endif
