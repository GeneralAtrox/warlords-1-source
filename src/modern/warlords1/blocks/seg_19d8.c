#include <stdint.h>

#include "block_words.h"
#include "hooks_group2.h"

/* 19d8:001a. Board selection marker: x at 2feeh, y at 2ff0h, type at 2fe8h, colour at 2fech (the marker's
   animation phase at 2feah stays). One ten-byte block from 2fe8h. */
void w1_record_board_selection_marker(uint16_t x, uint16_t y, uint16_t marker_type, uint16_t color,
                                      uint8_t *marker)
{
    w1b_put(marker, 0, 6, x);
    w1b_put(marker, 0, 8, y);
    w1b_put(marker, 0, 0, marker_type);
    w1b_put(marker, 0, 4, color);
}

/* 19d8:007a. If the entry count (2ff4h) is nonzero, zero it and the 21 words of each of the five parallel
   tables (9f84h, 9faeh, 9fd8h, a002h, a02ch). */
void w1_reset_board_table_entries(uint8_t *count, uint8_t *table_9f84, uint8_t *table_9fae,
                                  uint8_t *table_9fd8, uint8_t *table_a002, uint8_t *table_a02c)
{
    if (w1b_word(count, 0, 0) == 0) {
        return;
    }
    w1b_put(count, 0, 0, 0);
    for (uint16_t remaining = 21; remaining != 0; --remaining) {
        uint16_t offset = (uint16_t)((remaining - 1u) * 2u);
        w1b_put(table_a02c, 0, offset, 0);
        w1b_put(table_9f84, 0, offset, 0);
        w1b_put(table_9fae, 0, offset, 0);
        w1b_put(table_a002, 0, offset, 0);
        w1b_put(table_9fd8, 0, offset, 0);
    }
}

/* 19d8:00c0. Append an entry while the signed count (2ff4h) is at most 21. `table` is the DGROUP bytes
   from 9f82h through a057h holding the five arrays: first -> 9fd8h[n], second -> a002h[n], third -> 9faeh[n],
   mix_setup_poll_state(3) -> 9f84h[n], fourth -> a02ch[n]; then the count goes up one. Addresses wrap at 16
   bits as in the original. */
void w1_append_board_table_entry(uint16_t first, uint16_t second, uint16_t third, uint16_t fourth,
                                 uint8_t *count, uint8_t *table)
{
    const uint16_t anchor = 0x9f82u;
    uint16_t n = w1b_word(count, 0, 0);
    uint16_t index;

    if ((int16_t)n > 0x15) {
        return;
    }
    index = (uint16_t)(n * 2u);
    w1b_put(table, anchor, (uint16_t)(0x9fd8u + index), first);
    w1b_put(table, anchor, (uint16_t)(0xa002u + index), second);
    w1b_put(table, anchor, (uint16_t)(0x9faeu + index), third);
    w1b_put(table, anchor, (uint16_t)(0x9f84u + index), W1C_CALL(w1c_mix_setup_poll_state_g2)(3));
    index = (uint16_t)(w1b_word(count, 0, 0) * 2u);
    w1b_put(table, anchor, (uint16_t)(0xa02cu + index), fourth);
    w1b_put(count, 0, 0, (uint16_t)(w1b_word(count, 0, 0) + 1u));
}
