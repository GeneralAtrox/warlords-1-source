#include <stdint.h>

#include "block_words.h"
#include "hooks_r5_g2.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g4.h"

/* Save and load of the selected slot (segment 109f), round 7 group 4. The slot is the word at ds:a6b8, the file names
   are the word table at ds:00ba, the path is built at ds:9dfc from the save directory (ds:b2e8). */

#define SLOT_PATH 0x9dfcu
#define SAVE_DIRECTORY 0xb2e8u
#define SLOT_NAMES 0x00bau

/* 109f:000e. Selects slot 0 and loads it (109f:004a, original), answering its 1. `slot` is the word at ds:a6b8. */
uint16_t w1_load_default_save_slot(uint8_t *slot)
{
    w1b_put(slot, 0xa6b8u, 0xa6b8u, 0);
    return W1C_CALL(w1c_load_selected_save_slot_g4)();
}

/* 109f:002c. Selects slot 0 and saves it (109f:0108, original), answering its 1. */
uint16_t w1_save_default_game_slot(uint8_t *slot)
{
    w1b_put(slot, 0xa6b8u, 0xa6b8u, 0);
    return W1C_CALL(w1c_save_selected_game_slot_g4)();
}

/* 109f:004a. The path ds:9dfc is the save directory followed by the slot's file name (name table ds:00ba, slot
   word ds:a6b8); the saved game is read (109f:01a5, original). Status 0 (no file) and 2 (not a version 2 file)
   each sound the tone, select the board font (ds:25e6) and show an error text (ds:0244 or ds:025d) in a notice.
   Answers 1. `names` is the table at ds:00ba (eight words), `slot` the word at ds:a6b8, `font` the word at ds:25e6. */
uint16_t w1_load_selected_save_slot(const uint8_t *slot, const uint8_t *names, const uint8_t *font)
{
    int16_t status;

    W1C_CALL(w1c_strcpy_g4)(SLOT_PATH, SAVE_DIRECTORY);
    W1C_CALL(w1c_strcat_g4)(SLOT_PATH, w1b_word(names, SLOT_NAMES, (uint16_t)(SLOT_NAMES + 2u * w1b_word(slot, 0xa6b8u, 0xa6b8u))));
    status = W1C_CALL(w1c_read_saved_game_g4)();
    if (status == 0) {
        W1C_CALL(w1c_play_feedback_tone_g1)();
        W1C_CALL(w1c_set_font_g2)(w1b_word(font, 0x25e6u, 0x25e6u));
        W1C_CALL(w1c_draw_text_word_g4)(99, 7, 0x244u);
        W1C_CALL(w1c_draw_war_notice_g4)(0);
    } else if (status == 2) {
        W1C_CALL(w1c_play_feedback_tone_g1)();
        W1C_CALL(w1c_set_font_g2)(w1b_word(font, 0x25e6u, 0x25e6u));
        W1C_CALL(w1c_draw_text_word_g4)(0x61, 7, 0x25du);
        W1C_CALL(w1c_draw_war_notice_g4)(0);
    }
    return 1;
}

/* 109f:0108. The same path, then the saved game is written (109f:07b4, original). When that fails the attempt is
   removed (39e5:2ed0), the slots are scanned again (1000:008e), and the tone, board font and the text at ds:0277 in
   a notice report it; on success the slot's occupied word (ds:a6ba + 2 * slot) becomes 1. Answers 1.
   `occupied` is the word table at ds:a6ba (eight words). */
uint16_t w1_save_selected_game_slot(const uint8_t *slot, const uint8_t *names, const uint8_t *font, uint8_t *occupied)
{
    uint16_t selected = w1b_word(slot, 0xa6b8u, 0xa6b8u);

    W1C_CALL(w1c_strcpy_g4)(SLOT_PATH, SAVE_DIRECTORY);
    W1C_CALL(w1c_strcat_g4)(SLOT_PATH, w1b_word(names, SLOT_NAMES, (uint16_t)(SLOT_NAMES + 2u * selected)));
    if (W1C_CALL(w1c_write_saved_game_g4)() == 0) {
        W1C_CALL(w1c_remove_file_g4)(SLOT_PATH);
        W1C_CALL(w1c_scan_saved_game_slots_env)();
        W1C_CALL(w1c_play_feedback_tone_g1)();
        W1C_CALL(w1c_set_font_g2)(w1b_word(font, 0x25e6u, 0x25e6u));
        W1C_CALL(w1c_draw_text_word_g4)(99, 7, 0x277u);
        W1C_CALL(w1c_draw_war_notice_g4)(0);
    } else {
        w1b_put(occupied, 0xa6bau, (uint16_t)(0xa6bau + 2u * selected), 1);
    }
    return 1;
}
