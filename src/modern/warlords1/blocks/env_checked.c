#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_hooks.h"
#include "block_io.h"
#include "block_words.h"

/* Rebuilds that need a ready environment: the start-up state (screen, pictures, pointer, save directory) from
   research/check-envs.tsv, or DOS files read through INT 21h (tools/check_env.py, tools/check_files.py). */

W1C_CALLEE_HOOK(uint32_t, w1c_read_effect_sample_file_env, (uint16_t name, uint8_t *length))
W1C_CALLEE_HOOK(int16_t, w1c_load_packed_picture_env, (uint16_t picture, const uint8_t *path, uint16_t name))
W1C_CALLEE_HOOK(void, w1c_remap_planar_picture_colors_env, (uint16_t picture, uint16_t table))
W1C_CALLEE_HOOK(uint16_t, w1c_getcwd_env, (uint8_t *buffer, int16_t size))
W1C_CALLEE_HOOK(void, w1c_scan_saved_game_slots_env, (void))
W1C_CALLEE(void, w1c_set_pointer_shape_g3, (uint16_t record));
W1C_CALLEE(uint16_t, w1c_find_event_g3, (uint16_t selector, uint16_t filter, uint8_t *event, uint16_t consume));
W1C_CALLEE(int16_t, w1c_sprintf1_g3, (uint16_t destination, uint16_t format, uint16_t first));
W1C_CALLEE_HOOK(uint16_t, w1c_set_active_drawing_ink_env, (uint16_t ink))
W1C_CALLEE_HOOK(void, w1c_fill_board_bounds_env, (uint16_t context, int16_t x1, int16_t y1, int16_t x2, int16_t y2))
W1C_CALLEE_HOOK(void, w1c_draw_linked_board_captions_env, (uint16_t context, uint16_t captions, int16_t x, int16_t y))

/* cache_effect_sample (1fac:018c): loads effect `effect`'s sample file (record at 3ba0h + 10 * effect: name, driver
   entry, far buffer, length) through read_effect_sample_file (1fac:0282), which stores the length, and keeps the
   far pointer it returns in the record. */
void w1_cache_effect_sample(int16_t effect, uint8_t *records)
{
    uint8_t *record = records + (int16_t)(effect * 10);
    uint32_t sample = W1C_CALL(w1c_read_effect_sample_file_env)(w1b_word(record, 0, 0), record + 8);

    w1b_put(record, 0, 4, (uint16_t)sample);
    w1b_put(record, 0, 6, (uint16_t)(sample >> 16));
}

/* load_retail_dialog_picture (11a6:067c): the path is the save directory (b2e8h) and "picts\" (70ah) in aa64h;
   picture 0 RAZE, 1 WLC, 2 BEG, 3 HEAD (names at 711h, 71ah, 722h, 72ah) go into the dialog picture record 2eeh.
   On EGA (8716h zero) RAZE jumps from 06f6h to BEG's 073ah test. Both use 560h. WLC and HEAD use 754h
   and 734h respectively. Other IDs load nothing and return 1; a load
   failure returns 0. */
int16_t w1_load_retail_dialog_picture(int16_t id, uint8_t *path, const uint8_t *directory, const uint8_t *picts,
                                      const uint8_t *vga)
{
    static const uint16_t names[4] = {0x711u, 0x71au, 0x722u, 0x72au};
    static const uint16_t tables[4] = {0x560u, 0x754u, 0x560u, 0x734u};

    strcpy((char *)path, (const char *)directory);
    strcat((char *)path, (const char *)picts);
    if (id < 0 || id > 3) {
        return 1;
    }
    if (!W1C_CALL(w1c_load_packed_picture_env)(0x2eeu, path, names[id])) {
        return 0;
    }
    if (w1b_word(vga, 0, 0) == 0) {
        W1C_CALL(w1c_remap_planar_picture_colors_env)(0x2eeu, tables[id]);
    }
    return 1;
}

/* initialize_save_directory (1000:0000): the working directory (getcwd into b2e8h, 42h bytes; all zero when it
   fails, then "\"), with a trailing backslash, copied to a92ch; then the saved-game slots are scanned. */
void w1_initialize_save_directory(uint8_t *directory, uint8_t *copy)
{
    int16_t i;

    if (W1C_CALL(w1c_getcwd_env)(directory, 0x42) == 0) {
        memset(directory, 0, 0x42);
    }
    if (directory[0] == 0) {
        directory[0] = '\\';
    }
    for (i = 0; i < 0x43; i++) {
        if (directory[i] == 0) {
            if (directory[i - 1] != '\\') {
                directory[i] = '\\';
                directory[i + 1] = 0;
            }
            break;
        }
    }
    strcpy((char *)copy, (const char *)directory);
    W1C_CALL(w1c_scan_saved_game_slots_env)();
}

/* set_board_cursor_action (31e1:04e0): the command-panel action (bc14h) is written every call; the pointer shape
   (8326h) is rebuilt from its 12-byte source record at 8328h only when it changes. Returns 1. */
int16_t w1_set_board_cursor_action(int16_t shape, int16_t action, uint8_t *action_word, uint8_t *current_shape)
{
    w1b_put(action_word, 0, 0, (uint16_t)action);
    if (shape != (int16_t)w1b_word(current_shape, 0, 0)) {
        w1b_put(current_shape, 0, 0, (uint16_t)shape);
        W1C_CALL(w1c_set_pointer_shape_g3)((uint16_t)(shape * 12 + W1C_ADDR(0x8328, 0x77fa)));
    }
    return 1;
}

/* poll_and_dequeue_window_event (3457:000e): find_event (3457:006c) with consume 1. */
uint16_t w1_poll_and_dequeue_window_event(uint16_t selector, uint16_t filter, uint8_t *event)
{
    return W1C_CALL(w1c_find_event_g3)(selector, filter, event, 1);
}

/* draw_active_faction_caption (2d3c:0038): formats the turn number (7ea6h + 1, format 6b00h, into af30h) and the
   active side's name (word table 7each, format 6b04h, into aa44h), sets ink 3 on VGA (8716h) or 7 on EGA, fills
   the caption strip (13,168)-(403,178) in the board context (ad76h) and draws the linked captions at 68d0h.
   Returns 1. */
int16_t w1_draw_active_faction_caption(const uint8_t *turn, const uint8_t *names, const uint8_t *vga,
                                       const uint8_t *context)
{
    uint16_t side = w1b_word(turn, 0, 0);
    uint16_t board = w1b_word(context, 0, 0);

    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xaf30u, 0xa1c4u), W1C_ADDR(0x6b00u, 0x5f6au), (uint16_t)(side + 1));
    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xaa44u, 0x9d36u), W1C_ADDR(0x6b04u, 0x5f6eu), w1b_word(names, 0, (uint16_t)(side * 2)));
    W1C_CALL(w1c_set_active_drawing_ink_env)(w1b_word(vga, 0, 0) == 0 ? 7u : 3u);
    W1C_CALL(w1c_fill_board_bounds_env)(board, 0xd, 0xa8, 0x193, 0xb2);
    W1C_CALL(w1c_draw_linked_board_captions_env)(board, W1C_ADDR(0x68d0u, 0x5d3au), 0xd, 0xa8);
    return 1;
}

/* draw_faction_finance_status (2d3c:01b8): the active side's (7ea6h) gold (word table 20ceh), income (20e0h +
   14h * side, shown as 0 when negative), upkeep (20beh) and cities (20aeh), and the turn word b6d4h, each formatted
   into its caption field; ink 3 on VGA or 7 on EGA; the strip (13,178)-(625,198) is filled in the board context
   and the captions at 6908h are drawn. Returns 1. */
int16_t w1_draw_faction_finance_status(const uint8_t *turn, const uint8_t *tables, const uint8_t *count,
                                       const uint8_t *vga, const uint8_t *context)
{
    uint16_t side = w1b_word(turn, 0, 0);
    uint16_t board = w1b_word(context, 0, 0);
    int16_t income = (int16_t)w1b_word(tables, 0x20aeu, (uint16_t)(side * 0x14u + 0x20e0u));

    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xa86cu, 0x9b5cu), W1C_ADDR(0x6b12u, 0x5f7cu), w1b_word(tables, 0x20aeu, (uint16_t)(side * 2u + 0x20ceu)));
    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xa876u, 0x9b68u), W1C_ADDR(0x6b18u, 0x5f82u), (uint16_t)(income < 0 ? 0 : income));
    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xa894u, 0x9b86u), W1C_ADDR(0x6b1eu, 0x5f88u), w1b_word(tables, 0x20aeu, (uint16_t)(side * 2u + 0x20beu)));
    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xa920u, 0x9c12u), W1C_ADDR(0x6b24u, 0x5f8eu), w1b_word(tables, 0x20aeu, (uint16_t)(side * 2u + 0x20aeu)));
    W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xa970u, 0x9c62u), W1C_ADDR(0x6b27u, 0x5f91u), w1b_word(count, 0, 0));
    W1C_CALL(w1c_set_active_drawing_ink_env)(w1b_word(vga, 0, 0) == 0 ? 7u : 3u);
    W1C_CALL(w1c_fill_board_bounds_env)(board, 0xd, 0xb2, 0x271, 0xc6);
    W1C_CALL(w1c_draw_linked_board_captions_env)(board, W1C_ADDR(0x6908u, 0x5d72u), 0xd, 0xb2);
    return 1;
}
