#include <stdint.h>

#include "hooks_r10a.h"

/* Vector review and report windows (segment 200c), round 10 batch a. Block form from the disassembly. */

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

static void set_word(uint8_t *at, uint16_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
}

/* 200c:0e5a review_vector_linked_city. Row 0 takes the outgoing destination (ds:a08e), any other row the
   incoming source of that row (word ds:a098 + 2 * row); it becomes the reviewed city (ds:a07c), then the
   routes are gathered (200c:000c) and the review redrawn (200c:0516). `table` is ds:a08e. */
void w1_review_vector_linked_city_r10a(int16_t row, const uint8_t *table, uint8_t *city)
{
    uint16_t value = row == 0 ? word_at(table) : word_at(table + 10 + 2 * row);

    set_word(city, value);
    W1C_CALL(w1c_collect_routes_r10a)();
    W1C_CALL(w1c_draw_review_r10a)();
}

/* 200c:0e7e cycle_vector_review_city. Steps the reviewed city (ds:a07c) back (nonzero `backwards`) or on
   through the 80 city records of 100 bytes at ds:464b, wrapping, until one whose owner byte equals the low
   byte of the current side (ds:7ea6) or the start again; a different city is stored and the review redone. */
void w1_cycle_vector_review_city_r10a(int16_t backwards, uint8_t *city, const uint8_t *side, const uint8_t *cities)
{
    int16_t start = (int16_t)word_at(city);
    int16_t at = start;

    do {
        if (backwards != 0) {
            if (at == 0) {
                at = 0x50;
            }
            --at;
        } else {
            ++at;
            if (at == 0x50) {
                at = 0;
            }
        }
    } while (cities[(uint16_t)(at * 0x64)] != side[0] && at != start);
    if (at != (int16_t)word_at(city)) {
        set_word(city, (uint16_t)at);
        W1C_CALL(w1c_collect_routes_r10a)();
        W1C_CALL(w1c_draw_review_r10a)();
    }
}

/* 200c:1f6e cycle_report_hero. Steps the report index (ds:a0cc) by 1 (nonzero `backwards`) or by 11, modulo
   12, skipping entries of the table at ds:a0d2 that are -1; stores it, then with the pointer
   hidden redraws the report (200c:1a7a) and buttons 6eh and 6dh. */
void w1_cycle_report_hero_r10a(int16_t backwards, uint8_t *index, const uint8_t *table)
{
    int16_t at = (int16_t)word_at(index);

    do {
        at = (int16_t)((at + (backwards != 0 ? 1 : 11)) % 12);
    } while (word_at(table + 2 * at) == 0xffff);
    set_word(index, (uint16_t)at);
    W1C_CALL(w1c_hide_pointer_r10a)();
    W1C_CALL(w1c_draw_report_hero_r10a)();
    W1C_CALL(w1c_button_state_r10a)(0x6e, 1);
    W1C_CALL(w1c_button_state_r10a)(0x6d, 1);
    W1C_CALL(w1c_restore_pointer_r10a)();
}
