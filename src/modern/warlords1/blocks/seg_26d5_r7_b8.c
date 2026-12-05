#include <stdint.h>

#include "hooks_r7_g8.h"

/* Faction setup menu (segment 26d5). `control` is the table of eight control words (7e86h: 1 human, 0 computer),
   `difficulty` the eight computer levels (7e96h). */

/* 26d5:030c. Cycle one row: human becomes computer level 0, computer levels 0 to 2 go up by one, level 3 returns
   to human (level word reset to 0). The pointer is hidden, the row redrawn (26d5:03d4, original), the combined
   computer strength shown: the sum of the weight words (table 3f34h, indexed by level) of the computer rows (a sum
   over 97 shows 100) formatted into a1dah with format 3f1c and drawn at (240,178) 256 wide (3587:020e); then the
   pointer comes back. */
void w1_cycle_faction_setup_control(int16_t row, uint8_t *control, uint8_t *difficulty, const uint8_t *weights)
{
    uint16_t at = (uint16_t)(row * 2);
    int16_t total = 0;
    int16_t i;

    if (w1b_word(control, 0, at) == 1) {
        w1b_put(control, 0, at, 0);
        w1b_put(difficulty, 0, at, 0);
    } else if (w1b_word(difficulty, 0, at) == 3) {
        w1b_put(difficulty, 0, at, 0);
        w1b_put(control, 0, at, 1);
    } else {
        w1b_put(difficulty, 0, at, (uint16_t)(w1b_word(difficulty, 0, at) + 1));
    }
    W1C_CALL(w1c_hide_pointer_g2)();
    W1C_CALL(w1c_draw_setup_row_g8)(row);
    for (i = 0; i < 8; i++) {
        if (w1b_word(control, 0, (uint16_t)(i * 2)) == 0) {
            total = (int16_t)(total + (int16_t)w1b_word(weights, 0x3f34u,
                                                         (uint16_t)(0x3f34u + 2 * w1b_word(difficulty, 0, (uint16_t)(i * 2)))));
        }
    }
    if (total > 0x61) {
        total = 100;
    }
    W1C_CALL(w1c_sprintf1_g3)(0xa1dau, 0x3f1cu, (uint16_t)total);
    (void)W1C_CALL(w1c_draw_label_field_g2)(0xf0, 0xb2, 0xa1dau, 0x100);
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 26d5:046a. One poll of the setup menu: refresh the input cursor, take the first window event (3457:000e), turn a
   pointer event (kinds 2 and 4) into a menu item by the hit test (26d5:050c) and a key event (kind 7) by the
   shortcut decoder (26d5:05e2, from the record's key word). Start (15) and Continue (16) are returned; a row 0..7
   cycles that row's control (26d5:030c) and answers -1; no item and other event kinds answer -1. */
uint16_t w1_dispatch_faction_setup_input(void)
{
    uint8_t event[16] = {0};
    int16_t kind, item;

    W1C_CALL(w1c_refresh_input_cursor_g3)();
    W1C_CALL(w1c_dequeue_window_event_g5)(0xffffu, 0xffffu, event);
    kind = (int16_t)w1b_word(event, 0, 0);
    if (kind == 0 || kind == 1 || kind == 3) {
        return 0xffffu;
    }
    if (kind == 2 || kind == 4) {
        item = W1C_CALL(w1c_hit_test_setup_menu_g8)();
    } else if (kind == 7) {
        item = W1C_CALL(w1c_decode_setup_shortcut_g8)(w1b_word(event, 0, 2));
    } else {
        return 0xffffu;
    }
    if (item == 0xf) {
        return 0xf;
    }
    if (item == 0x10) {
        return 0x10;
    }
    if (item >= 0 && item < 8) {
        W1C_CALL(w1c_cycle_setup_control_g8)(item);
    }
    return 0xffffu;
}

/* 26d5:0008. Open the faction setup menu. The picture path (aa64h) is the save directory (b2e8h) and "picts\" (3e82h);
   SETUP.PCK (3e89h) is loaded into picture 3eaeh on VGA (word 8716h), ESETUP.PCK (3e93h) on EGA. The pictures are
   drawn onto the screen picture 880eh (two window copies, then the setup panel, the Start button and, with a saved
   game, the Continue button, by the blit callback ds:a6b0), the board font (word at 25e6h) selected, all eight rows
   set to human control with level 0 and drawn with their labels (words at 3ece and 3f0c), and the menu polled
   (26d5:046a) until Start (15, which also sets the new-game state, 26d5:0690) or Continue (16): the pressed button is
   drawn in its pressed state, the cursor word (2086h) cleared, the setup picture freed and, after Start with the
   computer-player word (2470h) set, every computer row's level word (209eh) set to 1 and sound effect 1 played; the
   closing message (3e9eh) is drawn. Returns 1 for Start and 0 for Continue. `directory` is the 66-byte block at
   b2e8h, `path` the block at aa64h, `picts` the string block at 3e82h (names follow at 3e89h and 3e93h). */
int16_t w1_open_faction_setup_menu(const uint8_t *directory, uint8_t *path, const uint8_t *picts, const uint8_t *vga,
                                   const uint8_t *saved, const uint8_t *font, uint8_t *control, uint8_t *difficulty,
                                   const uint8_t *row_y, const uint8_t *row_text, uint8_t *cursor,
                                   const uint8_t *computers, uint8_t *levels)
{
    uint64_t rectangle = 0;
    int16_t i, item = 0, started = 0, done = 0;

    if (W1C_CALL(w1c_mouse_available_g5)() == 0) {
        W1C_CALL(w1c_hide_pointer_g2)();
    }
    W1C_CALL(w1c_hide_pointer_g2)();
    for (i = 0; (path[i] = directory[i]) != 0; i++) {
    }
    for (i = 0; path[i] != 0; i++) {
    }
    {
        int16_t k = 0;

        while ((path[i + k] = picts[k]) != 0) {
            k++;
        }
    }
    (void)W1C_CALL(w1c_load_packed_picture_env)(0x3eaeu, path, w1b_word(vga, 0, 0) == 0 ? 0x3e93u : 0x3e89u);
    W1C_CALL(w1c_prepare_picture_g8)(0x50a, 0);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0, 0, 0x168, 0xa0);
    W1C_CALL(w1c_copy_picture_to_window_g2)(0x50a, &rectangle, 8, 5);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0, 0, 0xe0, 0xa0);
    W1C_CALL(w1c_copy_picture_to_window_g2)(0x50a, &rectangle, 0x198, 5);
    W1C_CALL(w1c_flush_screen_g8)(0);
    W1C_CALL(w1c_blit_g2)(0x3eaeu, 0, 0, 0x168, 0xa0, 0x880eu, 8, 5);
    W1C_CALL(w1c_blit_g2)(0x3eaeu, 0x168, 0, 0xd8, 0x9d, 0x880eu, 0x19c, 7);
    if (w1b_word(saved, 0, 0) != 0) {
        W1C_CALL(w1c_blit_g2)(0x3eaeu, 0x210, 0xb2, 0x6d, 0x12, 0x880eu, 0x30, 0x89);
    }
    W1C_CALL(w1c_set_font_g2)(w1b_word(font, 0, 0));
    for (i = 0; i < 8; i++) {
        w1b_put(difficulty, 0, (uint16_t)(2 * i), 0);
        w1b_put(control, 0, (uint16_t)(2 * i), 1);
        W1C_CALL(w1c_draw_setup_row_g8)(i);
        (void)W1C_CALL(w1c_draw_text_word_g4)(0x144, (int16_t)w1b_word(row_y, 0, (uint16_t)(2 * i)),
                                              w1b_word(row_text, 0, (uint16_t)(2 * i)));
    }
    W1C_CALL(w1c_restore_pointer_g2)();
    while (!done) {
        item = (int16_t)W1C_CALL(w1c_dispatch_setup_input_g8)();
        if (item == 0xf) {
            W1C_CALL(w1c_hide_pointer_g2)();
            W1C_CALL(w1c_blit_g2)(0x3eaeu, 0x160, 0xa0, 0x6c, 0x12, 0x880eu, 0xd8, 0x89);
            W1C_CALL(w1c_restore_pointer_g2)();
            W1C_CALL(w1c_start_game_g8)();
            started = 1;
            done = 1;
        } else if (item == 0x10) {
            W1C_CALL(w1c_hide_pointer_g2)();
            W1C_CALL(w1c_blit_g2)(0x3eaeu, 0x160, 0xb2, 0x6c, 0x12, 0x880eu, 0x30, 0x89);
            W1C_CALL(w1c_restore_pointer_g2)();
            done = 1;
        }
    }
    w1b_put(cursor, 0, 0, 0);
    W1C_CALL(w1c_run_cursor_g8)(0x2086u);
    (void)W1C_CALL(w1c_release_planes_word_g4)(0x3eaeu);
    if (started) {
        W1C_CALL(w1c_hide_pointer_g2)();
        if (w1b_word(computers, 0, 0) != 0) {
            for (i = 7; i >= 0; i--) {
                if (w1b_word(control, 0, (uint16_t)(2 * i)) != 1) {
                    w1b_put(levels, 0, (uint16_t)(2 * i), 1);
                }
            }
        }
        W1C_CALL(w1c_sound_effect_g8)(1);
        W1C_CALL(w1c_restore_pointer_g2)();
    }
    (void)W1C_CALL(w1c_draw_status_word_g8)(0x3e9eu);
    if (W1C_CALL(w1c_mouse_available_g5)() == 0) {
        W1C_CALL(w1c_restore_pointer_g2)();
    }
    return item == 0xf ? 1 : 0;
}
