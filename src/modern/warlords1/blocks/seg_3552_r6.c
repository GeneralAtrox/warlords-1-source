#include <stdint.h>
#include "block_edition.h"

#include "block_io.h"
#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"
#include "hooks_r6_g3.h"

/* Board windows (segment 3552). A window is 0x92 bytes: +0 the client context, +0x40 the frame context, +0x80 a
   rectangle, +0x88 the title (near pointer, heap), +0x8a the style (near pointer; its word at +2 is the far callback
   that takes (window, style, phase, argument)), +0x90 flags (1 fixed size, 2 owned storage). Style phases: 0 create,
   1 destroy, 2 draw the decoration, 3 after drawing, 4 bound the frame (argument: the frame rectangle). */

static uint16_t get16(const uint8_t *p, uint16_t at)
{
    return (uint16_t)((uint16_t)p[at] | ((uint16_t)p[at + 1u] << 8));
}

static void put16(uint8_t *p, uint16_t at, uint16_t value)
{
    p[at] = (uint8_t)value;
    p[at + 1u] = (uint8_t)(value >> 8);
}

/* 3552:020c. Push the current board window and make `window` current. `top` is the stack pointer word at ds:8698,
   `slots` the block from a4e8. Below a510 the current window (3552:0208) is stored at the pointer; at or past it the
   report 86bbh is made and nothing stored; the pointer advances by two either way and `window` is made current
   (3552:01da). */
void w1_push_board_window(uint16_t window, uint8_t *top, uint8_t *slots)
{
    const uint16_t offset = get16(top, 0);

    if (offset < W1C_ADDR(0xa510u, 0x9726u)) {
        const uint16_t saved = W1C_CALL(w1c_get_current_window_g3)();
        const uint16_t at = get16(top, 0);

        put16(top, 0, (uint16_t)(at + 2u));
        put16(slots, (uint16_t)(at - W1C_ADDR(0xa4e8u, 0x96feu)), saved);
    } else {
        W1C_CALL(w1c_diagnostic_g3)(W1C_ADDR(0x86bbu, 0x7b89u));
        put16(top, 0, (uint16_t)(get16(top, 0) + 2u));
    }
    (void)W1C_CALL(w1c_set_current_window_g3)(window);
}

