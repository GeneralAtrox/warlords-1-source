#include <stdint.h>
#include "block_edition.h"

#include "block_io.h"
#include "hooks_r5_g2.h"
#include "hooks_r6_g3.h"

/* Board windows (segment 3552); the layout is in seg_3552_r6.c. */

static uint16_t get16(const uint8_t *p, uint16_t at)
{
    return (uint16_t)((uint16_t)p[at] | ((uint16_t)p[at + 1u] << 8));
}

static void put16(uint8_t *p, uint16_t at, uint16_t value)
{
    p[at] = (uint8_t)value;
    p[at + 1u] = (uint8_t)(value >> 8);
}

/* 3552:000c. Create a board window. `window_offset` non-zero: the caller's 0x92 bytes (cleared first);
   zero: a new calloc'd one (39e5:1ec6, flag byte +0x90 = 2). A failed allocation reports 869ah (352b:0040) and
   returns 0. Flag bit 0 of `flags` is kept in +0x90; the style is the near offset stored at +0x8a (its far
   callback is the word at +2, called with window, style, phase, argument) and the title (when non-zero, text
   in `title`) is copied to the heap (39e5:2b3e) and its address kept at +0x88. Phase 0 runs, the pointer is
   hidden (17f0:04c6), and phase 4 gets a copy of the 8-byte frame rectangle; the frame context (+0x40;
   34b7:006a, flag: not fixed size) and the client context (+0) are initialised from it; either refused reports
   869ah too (the window stays allocated and the pointer hidden). Otherwise the window is pushed (3552:020c),
   phases 2 and 3 run, the pointer is restored (17f0:0486) and the window's near offset is returned. */
uint16_t w1_create_board_window(uint8_t *window, uint16_t window_offset, const uint8_t *rect, uint16_t title_offset,
                                const uint8_t *title, uint16_t style_offset, uint16_t flags)
{
    uint8_t local[8];
    uint16_t i;
    uint16_t copy = 0;

    if (window_offset == 0) {
        window_offset = W1C_CALL(w1c_calloc_g3)(1, 0x92);
        if (window_offset == 0) {
            W1C_CALL(w1c_diagnostic_g3)(W1C_ADDR(0x869au, 0x7b68u));
            return 0;
        }
        window = (uint8_t *)w1_near_pointer(window_offset);
        put16(window, 0x90, 2);
    } else {
        for (i = 0; i < 0x92u; ++i) {
            window[i] = 0;
        }
    }
    if ((flags & 1u) != 0) {
        window[0x90] |= 1u;
    }
    put16(window, 0x8a, style_offset);
    if (title_offset != 0) {
        copy = W1C_CALL(w1c_strdup_g3)(title);
    }
    put16(window, 0x88, copy);
    W1C_CALL(w1c_style_rect_g3)(window_offset, get16(window, 0x8a), 0, 0);
    W1C_CALL(w1c_hide_pointer_g2)();
    for (i = 0; i < 8u; ++i) {
        local[i] = rect[i];
    }
    W1C_CALL(w1c_style_rect_g3)(window_offset, get16(window, 0x8a), 4, local);
    if (W1C_CALL(w1c_initialize_context_g3)((uint16_t)(window_offset + 0x40u), 0, local,
                                            (uint16_t)((window[0x90] & 1u) == 0)) != 0 &&
        W1C_CALL(w1c_initialize_context_g3)(window_offset, 0, rect, 0) != 0) {
        W1C_CALL(w1c_push_window_g3)(window_offset);
        W1C_CALL(w1c_style_rect_g3)(window_offset, get16(window, 0x8a), 2, 0);
        W1C_CALL(w1c_style_rect_g3)(window_offset, get16(window, 0x8a), 3, 0);
        W1C_CALL(w1c_restore_pointer_g2)();
        return window_offset;
    }
    W1C_CALL(w1c_diagnostic_g3)(W1C_ADDR(0x869au, 0x7b68u));
    return 0;
}
