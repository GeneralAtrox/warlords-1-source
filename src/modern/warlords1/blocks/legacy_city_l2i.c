#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_l2i.h"
#include "hooks_r10a.h"
#include "production.h"

/* City production orders (segment 2f0e), legacy list 2i: thin wrappers over the rebuilt modern
   w1_repeat_city_production. The 80 city records at ds:4632h are 100 bytes each and match W1ProductionCity byte
   for byte; a side's gold is the word ds:20e0h + 20 side and its enhanced-production flag the word ds:209eh + 2
   side. */

static int16_t charge_city(uint8_t *record, const uint8_t *turn, uint8_t *players, const uint8_t *enhance)
{
    W1ProductionCity city;
    uint16_t side = w1b_word(turn, 0, 0);
    int16_t gold = (int16_t)w1b_word(players, 0, (uint16_t)(side * 20));
    int started;

    memcpy(&city, record, sizeof city);
#ifdef W1C_DEMO_102
    (void)enhance;
    started = w1_repeat_city_production(&city, 0, &gold);
#else
    started = w1_repeat_city_production(&city, w1b_word(enhance, 0, (uint16_t)(side * 2)) != 0, &gold);
#endif
    memcpy(record, &city, sizeof city);
    w1b_put(players, 0, (uint16_t)(side * 20), (uint16_t)gold);
    return (int16_t)started;
}

/* 2f0e:0f26 repeat_city_production. Prepares the review (16c7:0150(0, 0)), then the city ds:a352h repeats its unit
   when the side can pay: elapsed cleared, the build time (halved, rounded up, when enhanced) set and the cost
   charged; otherwise notice ds:74f0h. */
void w1b_repeat_city_production_l2i(const uint8_t *index, uint8_t *cities, const uint8_t *turn, uint8_t *players,
                                    const uint8_t *enhance)
{
    uint8_t *record = cities + 100 * (int16_t)w1b_word(index, 0, 0);
    uint16_t side = w1b_word(turn, 0, 0);

    W1C_CALL(w1c_prepare_review_r10a)(0, 0);
    if ((int16_t)w1b_word(players, 0, (uint16_t)(side * 20)) < (int8_t)record[0x42 + (int8_t)record[0x4c]]) {
        W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0x74f0, 0x696c));
        return;
    }
    charge_city(record, turn, players, enhance);
}

/* 2f0e:02b2 build_selected_city_unit. The reviewed city (near pointer ds:737eh into the records) lists its
   available unit types (+1ah, ten bytes); with a selected roster slot (word 7eh of the segment in ds:9392h, -1 for
   none) the slot's type starts: when the side cannot pay, notice ds:7380h and 0; else the type is set, the vector
   flag (+54h) cleared and the unit charged as a repeat, 1. Either way the city pointer is cleared, word bc14h of
   the segment in ds:9394h becomes 999, the panel is redrawn and the review prepared (1, 0). No city or no slot:
   0 at once. */
int16_t w1b_build_selected_city_unit_l2i(uint8_t *reviewed, const uint8_t *slot, uint8_t *cities, const uint8_t *turn,
                                         uint8_t *players, const uint8_t *enhance, uint8_t *action)
{
    uint16_t pointer = w1b_word(reviewed, 0, 0);
    uint8_t *record = cities + (int32_t)pointer - W1C_ADDR(0x4632, 0x3a90);
    int16_t roster[10];
    int16_t count = 0;
    int16_t type;
    int16_t result = 0;
    int16_t i;

    if (pointer == 0 || (int16_t)w1b_word(slot, 0, 0) == -1) {
        return 0;
    }
    for (i = 0; i < 10; ++i) {
        if (record[0x1a + i] != 0) {
            roster[count++] = i;
        }
    }
    type = roster[(int16_t)w1b_word(slot, 0, 0)];
    if ((int16_t)w1b_word(players, 0, (uint16_t)(w1b_word(turn, 0, 0) * 20)) < (int8_t)record[0x42 + type]) {
        W1C_CALL(w1c_war_notice_r10a)(W1C_ADDR(0x7380, 0x67ea));
    } else {
        record[0x4c] = (uint8_t)type;
        w1b_put(record, 0, 0x54, 0);
        result = charge_city(record, turn, players, enhance);
    }
    w1b_put(reviewed, 0, 0, 0);
    w1b_put(action, 0, 0, 999);
    W1C_CALL(w1c_redraw_panel_r10a)();
    W1C_CALL(w1c_prepare_review_r10a)(1, 0);
    return result;
}

/* 2f0e:09cc renew_human_city_production. From the city index ds:737ch up to 79 (the index is left at 80), each
   city of the side in turn (owner byte against the low byte of ds:7ea6h) gets its report built (2f0e:0ad8(city,
   text)); a nonzero report with the unit affordable and no turns remaining (+4eh) repeats the unit as
   2f0e:0f26 does. */
void w1b_renew_city_production_l2i(uint8_t *index, uint8_t *cities, const uint8_t *turn, uint8_t *players,
                                   const uint8_t *enhance)
{
    uint8_t text[80];

    while ((int16_t)w1b_word(index, 0, 0) < 0x50) {
        int16_t city = (int16_t)w1b_word(index, 0, 0);
        uint8_t *record = cities + 100 * city;
        if (record[0x19] == turn[0] && W1C_CALL(w1c_build_city_report_r10a)(city, text) != 0 &&
            (int8_t)record[0x42 + (int8_t)record[0x4c]] <=
                (int16_t)w1b_word(players, 0, (uint16_t)(w1b_word(turn, 0, 0) * 20)) &&
            record[0x4e] == 0) {
            charge_city(record, turn, players, enhance);
        }
        w1b_put(index, 0, 0, (uint16_t)(city + 1));
    }
}

/* 2f0e:066a choose_city_unit. When `slot` is below the roster count (word 7ch of the segment in ds:9392h), it
   becomes the selected slot (word 7eh; choosing it again sets `open`), every roster button gets a plain frame
   (inks 7 or 3 on VGA) at (x - 4, y - 1), 22h by 10h, x and y from the words at 4073:0034h and 4073:0040h, and
   the selected one a lit frame (0fh/8, VGA 2/5); then button 1ah is enabled and 1bh set to 2 when the slot's
   kind (word ds:b6b2h + 2 slot) is 5 or the side's flag (ds:20aeh + 2 side) is 1, else 1; `open` opens dialog
   0fh. `pos` starts at 4073:0030h, `kinds` at ds:b6b0h. */
void w1b_choose_city_unit_l2i(int16_t slot, int16_t open, const uint8_t *mode, uint8_t *roster, const uint8_t *pos,
                              const uint8_t *kinds, const uint8_t *turn, const uint8_t *flags)
{
    int vga = w1b_word(mode, 0, 0) != 0;
    int16_t plain = vga ? 3 : 7;
    int16_t count = (int16_t)w1b_word(roster, 0, 0);
    int16_t i;
    uint64_t rect = 0;

    if (slot >= count) {
        return;
    }
    if ((int16_t)w1b_word(roster, 0, 2) == slot) {
        open = 1;
    }
    w1b_put(roster, 0, 2, (uint16_t)slot);
    for (i = 0; i < count; ++i) {
        W1C_CALL(w1c_set_rectangle_bounds_g2)(&rect, (uint16_t)(w1b_word(pos, 0, (uint16_t)(4 + 2 * i)) - 4),
                                              (uint16_t)(w1b_word(pos, 0, (uint16_t)(0x10 + 2 * i)) - 1), 0x22, 0x10);
        W1C_CALL(w1c_draw_frame_l2i)(&rect, plain, plain);
    }
    if (slot != -1) {
        W1C_CALL(w1c_set_rectangle_bounds_g2)(&rect, (uint16_t)(w1b_word(pos, 0, (uint16_t)(4 + 2 * slot)) - 4),
                                              (uint16_t)(w1b_word(pos, 0, (uint16_t)(0x10 + 2 * slot)) - 1), 0x22, 0x10);
        W1C_CALL(w1c_draw_frame_l2i)(&rect, vga ? 2 : 0xf, vga ? 5 : 8);
    }
    W1C_CALL(w1c_button_state_r10a)(0x1a, 1);
    W1C_CALL(w1c_button_state_r10a)(0x1b, (int16_t)w1b_word(kinds, 0, (uint16_t)(2 + 2 * slot)) == 5 ||
                                              w1b_word(flags, 0, (uint16_t)(2 * w1b_word(turn, 0, 0))) == 1 ? 2 : 1);
    if (open != 0) {
        W1C_CALL(w1c_open_dialog_r10a)(0xf);
    }
}
