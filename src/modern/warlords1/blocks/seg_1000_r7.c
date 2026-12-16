#include <stdint.h>
#include "block_edition.h"

#include "block_words.h"
#include "hooks_r5g1.h"
#include "hooks_r5_g2.h"
#include "hooks_r6_g2.h"
#include "hooks_r6_g3.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g4.h"

/* Resource-disk prompt and the save picker's controls (segment 1000), round 7 group 4. */

/* 1000:059c. Formats "Put Disk %d in the drive now." (format ds:010e) with the disk's number (word table ds:0134)
   into the 80-byte text in the function's own frame (ds:df98 with one word argument), then probes the resource disks
   (1000:0214, original) until one of the bits in the disk's mask (word table ds:012c) is set; each miss sounds the tone,
   shows the pointer again and opens the text in a war notice (1312:2016), hiding the pointer before the next probe.
   `table` is the DGROUP block from ds:012c: the masks (four words) and the numbers (four words at ds:0134). */
void w1_wait_for_resource_disk(int16_t disk, const uint8_t *table)
{
    uint16_t mask = w1b_word(table, 0x012cu, (uint16_t)(0x012cu + 2u * (uint16_t)disk));

    W1C_CALL(w1c_sprintf1_g3)(0xdf98u, 0x010eu, w1b_word(table, 0x012cu, (uint16_t)(0x0134u + 2u * (uint16_t)disk)));
    for (;;) {
        W1C_CALL(w1c_hide_pointer_g1)();
        if ((mask & W1C_CALL(w1c_probe_resource_disk_g4)()) != 0) {
            break;
        }
        W1C_CALL(w1c_play_feedback_tone_g1)();
        W1C_CALL(w1c_restore_pointer_g1)();
        W1C_CALL(w1c_draw_war_notice_g4)(0xdf98u);
    }
    W1C_CALL(w1c_restore_pointer_g1)();
}

/* 1000:048e. Stores the picker mode (ds:95fa). A selection (ds:a6b8, -1 for none) is cleared when the mode is not 1
   and the selected slot is empty (occupied words ds:a6ba). Rows 7 down to 0: the button of the row (id table ds:00aa)
   is enabled in mode 1, else when the slot is occupied and its compatible word (ds:a6ca) is set. Rows 7 down to 0
   again: the label at ds:a6da + 16 * row is drawn at the row's x and y (ds:008a, ds:009a) in the selected font
   (ds:25d8) for the selected row and the other font (ds:25da) for the rest. Last, the action button (0x21 in mode 1,
   else 0x22) is enabled when something is selected and the button 0x20 unless the mode is 2.
   `mode_word` is ds:95fa, `slots` the block from ds:a6b8 (selection, occupied, compatible, labels), `rows` the block
   from ds:008a (x, y and button words, eight each) and `fonts` the words at ds:25d8. */
void w1_refresh_save_slot_controls(int16_t mode, uint8_t *mode_word, uint8_t *slots, const uint8_t *rows,
                                   const uint8_t *fonts)
{
    int16_t row;

    w1b_put(mode_word, 0x95fau, 0x95fau, (uint16_t)mode);
    if (w1b_word(slots, 0xa6b8u, 0xa6b8u) != 0xffffu && mode != 1 &&
        w1b_word(slots, 0xa6b8u, (uint16_t)(0xa6bau + 2u * w1b_word(slots, 0xa6b8u, 0xa6b8u))) == 0) {
        w1b_put(slots, 0xa6b8u, 0xa6b8u, 0xffffu);
    }
    for (row = 7; row >= 0; --row) {
        uint16_t at = (uint16_t)(2 * row);
        int16_t enabled = w1b_word(mode_word, 0x95fau, 0x95fau) == 1 ||
                          (w1b_word(slots, 0xa6b8u, (uint16_t)(0xa6bau + at)) != 0 &&
                           w1b_word(slots, 0xa6b8u, (uint16_t)(0xa6cau + at)) != 0);
        W1C_CALL(w1c_button_state_g2)((int16_t)w1b_word(rows, 0x008au, (uint16_t)(0x00aau + at)), enabled);
    }
    for (row = 7; row >= 0; --row) {
        uint16_t at = (uint16_t)(2 * row);
        uint16_t font = row == (int16_t)w1b_word(slots, 0xa6b8u, 0xa6b8u) ? w1b_word(fonts, 0x25d8u, 0x25d8u)
                                                                           : w1b_word(fonts, 0x25d8u, 0x25dau);
        W1C_CALL(w1c_set_font_g2)(font);
        W1C_CALL(w1c_draw_label_field_g2)((int16_t)w1b_word(rows, 0x008au, (uint16_t)(0x008au + at)),
                                          (int16_t)w1b_word(rows, 0x008au, (uint16_t)(0x009au + at)),
                                          (uint16_t)(0xa6dau + 16 * row), 0x79);
    }
    W1C_CALL(w1c_button_state_g2)(w1b_word(mode_word, 0x95fau, 0x95fau) == 1 ? 0x21 : 0x22,
                                  w1b_word(slots, 0xa6b8u, 0xa6b8u) != 0xffffu);
    W1C_CALL(w1c_button_state_g2)(0x20, w1b_word(mode_word, 0x95fau, 0x95fau) != 2);
}

/* The length of the NUL-terminated string at `address` in a block that starts at `anchor`, with the NUL. */
static uint16_t text_size(const uint8_t *block, uint16_t anchor, uint16_t address)
{
    uint16_t size = 0;

    while (block[(uint16_t)(address - anchor) + size++] != 0) {
    }
    return size;
}

/* 1000:03bc. Selects row `slot` (ds:a6b8). In save mode (ds:95fa = 1) the row's label is edited: a free slot starts
   from the 14 bytes at ds:0100 ("Warlords game"), a used one from its label (ds:a6da + 16 * slot) with its NUL, both
   copied to the edit buffer ds:95e6; the editor (16e8:0504, original) works on it at the row's x and y (ds:008a,
   ds:009a) for 15 characters with the fonts ds:25da and ds:25d8. Enter (0x0d) copies the text back over the label;
   any other ending key on a free slot clears the selection. Then the controls are refreshed with the mode
   (1000:048e, original). `rows` is the block from ds:008a (x then y words), `start` the 14 bytes at ds:0100,
   `fonts` the words at ds:25d8, `edit` the block from ds:95e6 (the buffer, then the mode word at ds:95fa) and
   `slots` the block from ds:a6b8 (selection, occupied, compatible, labels). */
void w1_select_saved_game_slot(int16_t slot, const uint8_t *rows, const uint8_t *start, const uint8_t *fonts,
                               uint8_t *edit, uint8_t *slots)
{
    uint16_t at = (uint16_t)(2u * (uint16_t)slot);
    /* Demo omits the eight compatibility words before the labels. */
    uint16_t label = (uint16_t)(W1C_ADDR(0x22u, 0x12u) + 16u * (uint16_t)slot);
    int16_t key;

    w1b_put(slots, 0xa6b8u, 0xa6b8u, (uint16_t)slot);
    if (w1b_word(edit, 0, 0x14u) == 1) {
        if (w1b_word(slots, 0xa6b8u, (uint16_t)(0xa6bau + at)) == 0) {
            uint16_t i;

            for (i = 0; i < 14; ++i) {
                edit[i] = start[i];
            }
        } else {
            uint16_t size = text_size(slots, 0, label);

            for (uint16_t i = 0; i < size; ++i) {
                edit[i] = slots[label + i];
            }
        }
        key = W1C_CALL(w1c_edit_board_text_g4)(W1C_ADDR(0x95e6u, 0x8aacu), w1b_word(rows, 0x008au, (uint16_t)(0x008au + at)),
                                               w1b_word(rows, 0x008au, (uint16_t)(0x009au + at)), 15, 0x79,
                                               w1b_word(fonts, 0x25d8u, 0x25dau), w1b_word(fonts, 0x25d8u, 0x25d8u));
        if (key == 0x0d) {
            uint16_t size = text_size(edit, W1C_ADDR(0x95e6u, 0x8aacu), W1C_ADDR(0x95e6u, 0x8aacu));

            for (uint16_t i = 0; i < size; ++i) {
                slots[label + i] = edit[i];
            }
        } else if (w1b_word(slots, 0xa6b8u, (uint16_t)(0xa6bau + at)) == 0) {
            w1b_put(slots, 0xa6b8u, 0xa6b8u, 0xffffu);
        }
    }
    W1C_CALL(w1c_refresh_save_slot_controls_g4)(w1b_word(edit, 0, 0x14u));
}
