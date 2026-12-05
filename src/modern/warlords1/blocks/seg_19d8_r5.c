#include <stdint.h>

#include "block_words.h"
#include "hooks_r5g1.h"

/* The tactical selection marker (segment 19d8). `marker` is the DGROUP block from ds:2fe0: last tick words at
   2fe0/2fe2, kind at 2fe8 (0 = none), frame at 2fea, option at 2fec, tile x and y at 2fee/2ff0, animation
   counter at 2ff6, image words at 2ffa + 2*kind, style words at 3006 + 2*kind. */

#define MARKER(address) w1b_word(marker, 0x2fe0u, (uint16_t)(address))
#define MARKER_PUT(address, value) w1b_put(marker, 0x2fe0u, (uint16_t)(address), (uint16_t)(value))

/* 19d8:0038. Redraw the tile under an active marker, then clear the marker kind. */
void w1_erase_tactical_selection_marker(uint8_t *marker)
{
    if (MARKER(0x2fe8u) != 0) {
        W1C_CALL(w1c_redraw_visible_tile_g1)(MARKER(0x2feeu), MARKER(0x2ff0u));
    }
    MARKER_PUT(0x2fe8u, 0);
}

/* 19d8:0172. On every fourth tick, with a marker active, draw its current frame at the tile and step the
   frame (modulo four). */
void w1_advance_board_marker_frame(uint16_t tick, uint8_t *marker)
{
    if ((tick & 3u) == 0 && MARKER(0x2fe8u) != 0) {
        W1C_CALL(w1c_draw_selection_cursor_g1)(MARKER(0x2feeu), MARKER(0x2ff0u),
                                               (uint16_t)(MARKER(MARKER(0x2fe8u) * 2u + 0x2ffau) + MARKER(0x2feau)),
                                               MARKER(MARKER(0x2fe8u) * 2u + 0x3006u), MARKER(0x2fecu));
        MARKER_PUT(0x2feau, (uint16_t)((MARKER(0x2feau) + 1u) & 3u));
    }
}

/* 19d8:0056. Settle the marker animation: frames for ticks 3, 2, 1, 0. */
void w1_settle_board_marker_animation(void)
{
    int16_t tick = 4;

    while (tick != 0) {
        W1C_CALL(w1c_advance_marker_frame_g1)((uint16_t)(tick - 1));
        tick--;
    }
}

/* 19d8:010a. Step the marker animation when the BIOS tick count changed, except in the last four seconds
   before midnight (DOS time 23:59:56 or later): the stored tick words (2fe0, 2fe2) are updated, the counter
   (2ff6) goes up modulo eight and the frame routine receives it. */
void w1_tick_board_marker_animation(uint8_t *marker)
{
    uint8_t time[4];
    uint8_t ticks[4];
    uint16_t low, high;

    W1C_CALL(w1c_dos_time_g1)(time);
    if (time[0] == 0x17 && time[1] == 0x3b && time[2] >= 0x38) {
        return;
    }
    W1C_CALL(w1c_bios_ticks_g1)(0, ticks);
    low = (uint16_t)(ticks[0] | ((uint16_t)ticks[1] << 8));
    high = (uint16_t)(ticks[2] | ((uint16_t)ticks[3] << 8));
    if (low != MARKER(0x2fe0u) || high != MARKER(0x2fe2u)) {
        uint16_t counter;

        MARKER_PUT(0x2fe0u, low);
        MARKER_PUT(0x2fe2u, high);
        counter = (uint16_t)((MARKER(0x2ff6u) + 1u) & 7u);
        MARKER_PUT(0x2ff6u, counter);
        W1C_CALL(w1c_advance_marker_frame_g1)(counter);
    }
}
