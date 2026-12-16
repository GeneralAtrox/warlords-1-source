#include <stdint.h>
#include "block_edition.h"

#include "block_io.h"
#include "block_words.h"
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

/* 3552:025a. Set a window's title: free the old copy (word +0x88, when set; 39e5:1d0a), store a heap copy of the
   new text (39e5:2b3e, near offset in `title`) in its place; when that gives nothing report 869ah (352b:0040) and
   clear the word; then run the style (the near offset in word +0x8a, its word at +2 is the callback) with phase 2
   and argument 0. `window` holds the window's bytes and `window_offset` its near offset. */
void w1_set_board_window_title(uint8_t *window, uint16_t window_offset, const uint8_t *title)
{
    const uint16_t old = get16(window, 0x88);
    uint16_t copy;

    if (old != 0) {
        W1C_CALL(w1c_free_near_heap_block)(old);
    }
    copy = W1C_CALL(w1c_strdup_g3)(title);
    put16(window, 0x88, copy);
    if (copy == 0) {
        W1C_CALL(w1c_diagnostic_g3)(W1C_ADDR(0x869au, 0x7b68u));
        put16(window, 0x88, 0);
    }
    W1C_CALL(w1c_style_phase_g3)(window_offset, get16(window, 0x8a), 2, 0);
}

/* 3552:016a. Destroy a board window: hide the pointer (17f0:04c6), pop the current window (3552:0246), run the
   style with phase 1, release the client and frame contexts (34b7:0194 on the window and on +0x40), free the title
   (when set) and the window itself when its flag byte +0x90 has bit 1 (39e5:1d0a), and restore the pointer
   (17f0:0486). */
void w1_destroy_board_window(const uint8_t *window, uint16_t window_offset)
{
    W1C_CALL(w1c_hide_pointer_g2)();
    W1C_CALL(w1c_pop_window_g3)();
    W1C_CALL(w1c_style_phase_g3)(window_offset, get16(window, 0x8a), 1, 0);
    (void)W1C_CALL(w1c_release_context_g3)(window_offset);
    (void)W1C_CALL(w1c_release_context_g3)((uint16_t)(window_offset + 0x40u));
    if (get16(window, 0x88) != 0) {
        W1C_CALL(w1c_free_near_heap_block)(get16(window, 0x88));
    }
    if ((window[0x90] & 2u) != 0) {
        W1C_CALL(w1c_free_near_heap_block)(window_offset);
    }
    W1C_CALL(w1c_restore_pointer_g2)();
}
