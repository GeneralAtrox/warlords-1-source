#include <stdint.h>

#include "block_hooks.h"
#include "block_words.h"

/* Demo 1.02 save picker, resource-disk prompt and the save and load of the selected slot (segment 1000).
   The Demo keeps the picker's globals at other DGROUP offsets than Retail 2.10 and has no version word per
   slot, so these are Demo C, not wrappers of the Retail functions. Callees run as the original code. */
W1C_CALLEE_HOOK(void, w1c_d3a_button_state, (int16_t id, int16_t state))
W1C_CALLEE_HOOK(void, w1c_d3a_set_font, (uint16_t font))
W1C_CALLEE_HOOK(int16_t, w1c_d3a_draw_label_field, (int16_t x, int16_t y, uint16_t text, int16_t width))
W1C_CALLEE_HOOK(int16_t, w1c_d3a_sprintf1, (uint16_t destination, uint16_t format, int16_t first))
W1C_CALLEE_HOOK(void, w1c_d3a_hide_pointer, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_d3a_probe_resource_disk, (void))
W1C_CALLEE_HOOK(void, w1c_d3a_play_tone, (void))
W1C_CALLEE_HOOK(void, w1c_d3a_restore_pointer, (void))
W1C_CALLEE_HOOK(void, w1c_d3a_draw_war_notice, (uint16_t text))
W1C_CALLEE_HOOK(uint16_t, w1c_d3a_strcpy, (uint16_t destination, uint16_t source))
W1C_CALLEE_HOOK(uint16_t, w1c_d3a_strcat, (uint16_t destination, uint16_t source))
W1C_CALLEE_HOOK(int16_t, w1c_d3a_read_saved_game, (void))
W1C_CALLEE_HOOK(int16_t, w1c_d3a_write_saved_game, (void))
W1C_CALLEE_HOOK(int16_t, w1c_d3a_remove_file, (uint16_t name))
W1C_CALLEE_HOOK(void, w1c_d3a_scan_saved_game_slots, (void))
W1C_CALLEE_HOOK(int16_t, w1c_d3a_draw_text, (int16_t x, int16_t y, uint16_t text))

#define DEMO_SELECTION 0x99c8u
#define DEMO_OCCUPIED 0x99cau
#define DEMO_LABELS 0x99dau
#define DEMO_ROWS 0x008au
#define DEMO_NAMES 0x00bau
#define DEMO_PATH 0x92c2u
#define DEMO_SAVE_DIRECTORY 0xa56eu

/* Demo 1000:0454 (255 bytes). Stores the picker mode (ds:8ac0). A selection (ds:99c8, -1 for none) is cleared
   when the mode is not 1 and the selected slot is empty (occupied words ds:99ca). Rows 7 down to 0: the row's
   button (id table ds:00aa) is enabled in mode 1 or when its slot is occupied. Rows 7 down to 0 again: the label
   ds:99da + 16 * row is drawn at the row's x and y (ds:008a, ds:009a), width 79h, in the font ds:1cd2 for the
   selected row and ds:1cd4 for the others. Last the action button (21h in mode 1, else 22h) is enabled when a
   slot is selected and button 20h unless the mode is 2. `slots` is the block from ds:99c8 (selection, occupied,
   labels), `rows` the block from ds:008a (x, y, button words, eight each), `fonts` the words at ds:1cd2. */
void w1_demo_refresh_save_slot_controls(int16_t mode, uint8_t *mode_word, uint8_t *slots, const uint8_t *rows,
                                        const uint8_t *fonts)
{
    int16_t row;

    w1b_put(mode_word, 0x8ac0u, 0x8ac0u, (uint16_t)mode);
    if (w1b_word(slots, DEMO_SELECTION, DEMO_SELECTION) != 0xffffu && mode != 1 &&
        w1b_word(slots, DEMO_SELECTION,
                 (uint16_t)(DEMO_OCCUPIED + 2u * w1b_word(slots, DEMO_SELECTION, DEMO_SELECTION))) == 0) {
        w1b_put(slots, DEMO_SELECTION, DEMO_SELECTION, 0xffffu);
    }
    for (row = 7; row >= 0; --row) {
        uint16_t at = (uint16_t)(2 * row);
        int16_t enabled = w1b_word(mode_word, 0x8ac0u, 0x8ac0u) == 1 ||
                          w1b_word(slots, DEMO_SELECTION, (uint16_t)(DEMO_OCCUPIED + at)) != 0;
        W1C_CALL(w1c_d3a_button_state)((int16_t)w1b_word(rows, DEMO_ROWS, (uint16_t)(0x00aau + at)), enabled);
    }
    for (row = 7; row >= 0; --row) {
        uint16_t at = (uint16_t)(2 * row);
        uint16_t font = row == (int16_t)w1b_word(slots, DEMO_SELECTION, DEMO_SELECTION)
                            ? w1b_word(fonts, 0x1cd2u, 0x1cd2u) : w1b_word(fonts, 0x1cd2u, 0x1cd4u);
        W1C_CALL(w1c_d3a_set_font)(font);
        W1C_CALL(w1c_d3a_draw_label_field)((int16_t)w1b_word(rows, DEMO_ROWS, (uint16_t)(0x008au + at)),
                                           (int16_t)w1b_word(rows, DEMO_ROWS, (uint16_t)(0x009au + at)),
                                           (uint16_t)(DEMO_LABELS + 16 * row), 0x79);
    }
    W1C_CALL(w1c_d3a_button_state)(w1b_word(mode_word, 0x8ac0u, 0x8ac0u) == 1 ? 0x21 : 0x22,
                                   w1b_word(slots, DEMO_SELECTION, DEMO_SELECTION) != 0xffffu);
    W1C_CALL(w1c_d3a_button_state)(0x20, w1b_word(mode_word, 0x8ac0u, 0x8ac0u) != 2);
}

/* Demo 1000:0558 (82 bytes). Formats "Put Disk %d in the drive now." (ds:010e) with the disk number into the
   80-byte text of its own frame (ds:df98 on the checker's stack), then hides the pointer and probes the resource
   disks (1000:01da) until a bit of the disk's mask (word table ds:012c) is set; each miss sounds the tone, shows
   the pointer and opens the text in a war notice. The pointer is shown again at the end. `masks` is ds:012c. */
void w1_demo_wait_for_resource_disk(int16_t disk, const uint8_t *masks)
{
    uint16_t mask = w1b_word(masks, 0x012cu, (uint16_t)(0x012cu + 2u * (uint16_t)disk));

    W1C_CALL(w1c_d3a_sprintf1)(0xdf98u, 0x010eu, disk);
    for (;;) {
        W1C_CALL(w1c_d3a_hide_pointer)();
        if ((mask & W1C_CALL(w1c_d3a_probe_resource_disk)()) != 0) {
            break;
        }
        W1C_CALL(w1c_d3a_play_tone)();
        W1C_CALL(w1c_d3a_restore_pointer)();
        W1C_CALL(w1c_d3a_draw_war_notice)(0xdf98u);
    }
    W1C_CALL(w1c_d3a_restore_pointer)();
}

/* The save path ds:92c2: the save directory (ds:a56e) and the selected slot's file name (table ds:00ba). */
static void build_slot_path(const uint8_t *selection, const uint8_t *names)
{
    uint16_t slot = w1b_word(selection, DEMO_SELECTION, DEMO_SELECTION);

    W1C_CALL(w1c_d3a_strcpy)(DEMO_PATH, DEMO_SAVE_DIRECTORY);
    W1C_CALL(w1c_d3a_strcat)(DEMO_PATH, w1b_word(names, DEMO_NAMES, (uint16_t)(DEMO_NAMES + 2u * slot)));
}

/* The failure report: tone, the board font (ds:1ce0) and `text` at 63h, 7 in a war notice. */
static void report_failure(const uint8_t *font, uint16_t text)
{
    W1C_CALL(w1c_d3a_play_tone)();
    W1C_CALL(w1c_d3a_set_font)(w1b_word(font, 0x1ce0u, 0x1ce0u));
    W1C_CALL(w1c_d3a_draw_text)(99, 7, text);
    W1C_CALL(w1c_d3a_draw_war_notice)(0);
}

/* Demo 1000:09cc (125 bytes). Builds the slot path and reads the saved game (1000:0ae6); a zero result reports
   "Error occured in loading" (ds:023c). Answers 1. Unlike Retail there is no separate wrong-version notice. */
uint16_t w1_demo_load_selected_save_slot(const uint8_t *selection, const uint8_t *names, const uint8_t *font)
{
    build_slot_path(selection, names);
    if (W1C_CALL(w1c_d3a_read_saved_game)() == 0) {
        report_failure(font, 0x023cu);
    }
    return 1;
}

/* Demo 1000:0a49 (157 bytes). Builds the slot path and writes the saved game (1000:1041). On failure the file is
   removed (2fac:7f0c), the slots are scanned again (1000:008e) and "Error occured in saving" (ds:0255) is
   reported; on success the slot's occupied word (ds:99ca + 2 * slot) becomes 1. Answers 1. `slots` is the block
   from ds:99c8 (the selection, then the eight occupied words). */
uint16_t w1_demo_save_selected_game_slot(uint8_t *slots, const uint8_t *names, const uint8_t *font)
{
    build_slot_path(slots, names);
    if (W1C_CALL(w1c_d3a_write_saved_game)() == 0) {
        W1C_CALL(w1c_d3a_remove_file)(DEMO_PATH);
        W1C_CALL(w1c_d3a_scan_saved_game_slots)();
        report_failure(font, 0x0255u);
    } else {
        uint16_t slot = w1b_word(slots, DEMO_SELECTION, DEMO_SELECTION);
        w1b_put(slots, DEMO_SELECTION, (uint16_t)(DEMO_OCCUPIED + 2u * slot), 1);
    }
    return 1;
}
