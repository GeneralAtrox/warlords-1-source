#include <stdint.h>
#include "block_hooks.h"
#include "block_io.h"
#include "hooks_r5g1.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g5.h"
#include "hooks_r7_g8.h"

/* Round 9 g: the board's keyboard shortcut dispatcher (1312:0540). Ghidra garbles it; the C follows the
   disassembly, including the jump table at 1312:0916 for 'c'..'n'. */

W1C_CALLEE(void, w1c_pick_production_2f0e_066a_r9f, (int16_t row, int16_t slot));
W1C_CALLEE(void, w1c_board_action_1a12_0b9a_r9f, (void));

/* 17f0:01c6 move the pointer to a screen point; 1583:0054 translate a key through the pull-down menu (in place);
   39e5:220a the run-time's tolower; 1312:0a56 / 09f6 / 0a36 the panel's own key handlers (nonzero: handled);
   3232:019a the end-turn or quit prompt; 1698:0026 the second cursor run; 155c:* dialog builders and 1888:* their
   runners; 1b90:0970 clear the view marker; 1c8b:0076, 200c:22b6 board actions; 200c:1492 / 0dda availability. */
W1C_CALLEE_HOOK(void, w1c_move_pointer_17f0_01c6_r9g, (uint16_t x, uint16_t y))
W1C_CALLEE_HOOK(void, w1c_menu_key_1583_0054_r9g, (uint16_t menu, uint8_t *key[2]))
W1C_CALLEE_HOOK(int16_t, w1c_ms_tolower_r9g, (int16_t c))
W1C_CALLEE_HOOK(int16_t, w1c_panel_key_1312_0a56_r9g, (int16_t key))
W1C_CALLEE_HOOK(int16_t, w1c_modal_key_1312_09f6_r9g, (int16_t key))
W1C_CALLEE_HOOK(int16_t, w1c_ctrl_w_key_1312_0a36_r9g, (int16_t key))
W1C_CALLEE_HOOK(void, w1c_turn_prompt_3232_019a_r9g, (int16_t quit))
W1C_CALLEE_HOOK(void, w1c_run_cursor_1698_0026_r9g, (uint16_t address))
W1C_CALLEE_HOOK(uint16_t, w1c_build_dialog_155c_01ea_r9g, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_build_dialog_155c_0222_r9g, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_build_dialog_155c_025a_r9g, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_build_dialog_155c_0206_r9g, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_build_dialog_155c_01ce_r9g, (void))
W1C_CALLEE_HOOK(void, w1c_run_dialog_1888_140a_r9g, (void))
W1C_CALLEE_HOOK(void, w1c_run_dialog_1888_11a8_r9g, (int16_t mode))
W1C_CALLEE_HOOK(void, w1c_run_dialog_1888_148a_r9g, (void))
W1C_CALLEE_HOOK(void, w1c_run_dialog_1888_144a_r9g, (void))
W1C_CALLEE_HOOK(void, w1c_run_dialog_1888_13ca_r9g, (void))
W1C_CALLEE_HOOK(void, w1c_clear_view_mark_1b90_0970_r9g, (void))
W1C_CALLEE_HOOK(void, w1c_board_action_1c8b_0076_r9g, (void))
W1C_CALLEE_HOOK(void, w1c_board_action_200c_22b6_r9g, (void))
W1C_CALLEE_HOOK(int16_t, w1c_can_open_200c_1492_r9g, (void))
W1C_CALLEE_HOOK(int16_t, w1c_can_open_200c_0dda_r9g, (void))

typedef uint16_t (*BuildFn)(void);
typedef void (*RunFn)(void);

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

static void put_word(uint8_t *at, uint16_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
}

/* Open a board dialog: DS:0B94h = 1, its descriptor to DS:9E74h, then its runner. */
static void open_dialog(uint8_t *flags, uint8_t *state, BuildFn build, RunFn run)
{
    put_word(flags + 8, 1);
    put_word(state + 4, build());
    run();
}

/* Keys that only post a deferred board action (the word at ES:BC12h, ES = DS:92B8h). */
static int action_for_key(int16_t key)
{
    static const int16_t keys[] = {0x11, 'b', 'c', 'd', 'f', 'g', 'h', 'i', 'a', 'p', 'q', 'r', 's', 't', 'w', 'z',
                                   0x112, 0x2f, 0x3f};
    static const int16_t actions[] = {4, 0xd, 0x1b, 0x12, 0x1f, 0x22, 0x2b, 0x20, 0x25, 0x24, 0x1d, 0xc, 0x23, 0x11,
                                      0xe, 0x1a, 0x16, 1, 1};
    unsigned i;

    for (i = 0; i < sizeof keys / sizeof keys[0]; ++i)
        if (keys[i] == key)
            return actions[i];
    return -1;
}

/* 1312:0540: the board's key handler (key, menu_keys). It first moves the pointer to the focused button
   (descriptor word at DS:9E74h + 16h * DS:9E70h). Nothing more while DS:0B96h is set. With menu_keys and no dialog
   open (DS:0B94h) the pull-down menu 1F50h translates the key; capitals are lowered; the panel's three handlers
   come first. In the side-panel mode (DS:2A04h) '+'/143h prompt and 13Fh..142h pick production rows; otherwise,
   on the board (DS:0B8Ch = 1) with no dialog, the shortcut runs. Always returns 0. */
int16_t w1_dispatch_board_key_r9g(int16_t key, int16_t menu_keys, uint8_t *state, uint8_t *flags,
                                  const uint8_t *mode, uint8_t *view, uint8_t *action, const uint8_t *side,
                                  uint8_t *armies)
{
    uint16_t button = (uint16_t)(0x16u * word_at(state) + word_at(w1_near_pointer(word_at(state + 4))));
    uint32_t point = W1C_CALL(w1c_default_button_focus_g1)((uint8_t *)w1_near_pointer(button));
    uint8_t screen[4];
    int found, i;

    put_word(screen, (uint16_t)point);
    put_word(screen + 2, (uint16_t)(point >> 16));
    W1C_CALL(w1c_window_point_to_screen_g1)(screen);
    W1C_CALL(w1c_move_pointer_17f0_01c6_r9g)(word_at(screen), word_at(screen + 2));
    if (word_at(flags + 10) != 0)
        return 0;
    if (menu_keys != 0 && word_at(flags + 8) == 0) {
        uint8_t cell[2];
        put_word(cell, (uint16_t)key);
        W1C_CALL(w1c_menu_key_1583_0054_r9g)(0x1f50, (uint8_t **)cell);
        key = (int16_t)word_at(cell);
    }
    if (key >= 'A' && key <= 'Z')
        key = W1C_CALL(w1c_ms_tolower_r9g)(key);
    if (W1C_CALL(w1c_panel_key_1312_0a56_r9g)(key) != 0 || W1C_CALL(w1c_modal_key_1312_09f6_r9g)(key) != 0 ||
        W1C_CALL(w1c_ctrl_w_key_1312_0a36_r9g)(key) != 0)
        return 0;
    if (word_at(mode) != 0) {
        if (key == 0x2b || key == 0x143)
            W1C_CALL(w1c_turn_prompt_3232_019a_r9g)(0);
        else if (key >= 0x13f && key <= 0x142)
            W1C_CALL(w1c_pick_production_2f0e_066a_r9f)((int16_t)(key - 0x13f), 0);
        return 0;
    }
    if (word_at(flags) != 1 || word_at(flags + 8) != 0)
        return 0;
    found = action_for_key(key);
    if (found >= 0) {
        put_word(action, (uint16_t)found);
        return 0;
    }
    switch (key) {
    case 0x20: W1C_CALL(w1c_board_action_1a12_0b9a_r9f)(); break;
    case 0x2a: case 0x144: W1C_CALL(w1c_turn_prompt_3232_019a_r9g)(1); break;
    case 0x2b: case 0x3d: case 0x143: W1C_CALL(w1c_turn_prompt_3232_019a_r9g)(0); break;
    case 0x2d: case 0x5f:
        if ((word_at(view) | word_at(view + 2)) != 0) {
            W1C_CALL(w1c_clear_view_mark_1b90_0970_r9g)();
            put_word(view, 0);
            put_word(view + 2, 0);
            (void)W1C_CALL(w1c_redraw_tactical_view_g5)();
        }
        break;
    case 'j': W1C_CALL(w1c_board_action_200c_22b6_r9g)(); break;
    case 'n': W1C_CALL(w1c_board_action_1c8b_0076_r9g)(); break;
    case 'o':
        open_dialog(flags, state, &W1C_CALL(w1c_build_dialog_155c_01ea_r9g), &W1C_CALL(w1c_run_dialog_1888_140a_r9g));
        break;
    case 0x126: case 0x11f:
        put_word(flags + 8, 1);
        put_word(state + 4, W1C_CALL(w1c_build_dialog_155c_0222_r9g)());
        W1C_CALL(w1c_run_dialog_1888_11a8_r9g)(key == 0x11f);
        break;
    case 'k':
        if (W1C_CALL(w1c_can_open_200c_1492_r9g)() == 0)
            W1C_CALL(w1c_play_feedback_tone_g1)();
        else
            open_dialog(flags, state, &W1C_CALL(w1c_build_dialog_155c_025a_r9g),
                        &W1C_CALL(w1c_run_dialog_1888_148a_r9g));
        break;
    case 'l':
        if (W1C_CALL(w1c_can_open_200c_0dda_r9g)() == 0)
            W1C_CALL(w1c_play_feedback_tone_g1)();
        else
            open_dialog(flags, state, &W1C_CALL(w1c_build_dialog_155c_0206_r9g),
                        &W1C_CALL(w1c_run_dialog_1888_144a_r9g));
        break;
    case 'm':
        if ((word_at(view) | word_at(view + 2)) == 0) {
            W1C_CALL(w1c_play_feedback_tone_g1)();
        } else {
            W1C_CALL(w1c_clear_view_mark_1b90_0970_r9g)();
            open_dialog(flags, state, &W1C_CALL(w1c_build_dialog_155c_01ce_r9g),
                        &W1C_CALL(w1c_run_dialog_1888_13ca_r9g));
        }
        break;
    case 0x118: W1C_CALL(w1c_run_cursor_g8)(0x2086); break;
    case 0x132: W1C_CALL(w1c_run_cursor_1698_0026_r9g)(0x208c); break;
    case 0x169:
        for (i = 0; i < 40; ++i)
            armies[100 * i] = side[0];
        W1C_CALL(w1c_prepare_review_g8)(1, 1);
        break;
    case 0x13c: case 0x13e: case 0x13f: case 0x140: case 0x141: case 0x142: case 0x168: case 0x16c:
        break;
    default:
        W1C_CALL(w1c_play_feedback_tone_g1)();
        break;
    }
    return 0;
}
