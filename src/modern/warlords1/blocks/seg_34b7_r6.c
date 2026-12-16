#include <stdint.h>
#include "block_edition.h"

#include "block_io.h"
#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"
#include "hooks_r6_g3.h"

/* Drawing contexts (segment 34b7). A context is 0x40 bytes: +0 the picture (near pointer), +2 and +0xa two copies of
   the rectangle, +0x12 flags (1 saved backup, 2 and 4 owned storage), +0x14 the backup picture, +0x32 the backup
   rectangle, +0x3a ink, +0x3c. */

static uint16_t get16(const uint8_t *p, uint16_t at)
{
    return (uint16_t)((uint16_t)p[at] | ((uint16_t)p[at + 1u] << 8));
}

static void put16(uint8_t *p, uint16_t at, uint16_t value)
{
    p[at] = (uint8_t)value;
    p[at + 1u] = (uint8_t)(value >> 8);
}

/* 34b7:0218. Push the current context on the context stack and make `context` current. `top` is the stack pointer
   word at ds:85ec; `slots` the block from a4d4. Below a4fc the current context (34b7:0214) is stored at the pointer;
   at or past it the stack-full report (352b:0040 with 861dh) is made and nothing is stored. The pointer advances
   by two either way, then `context` is made current (34b7:01fa). */
void w1_push_drawing_context(uint16_t context, uint8_t *top, uint8_t *slots)
{
    const uint16_t offset = get16(top, 0);

    if (offset < W1C_ADDR(0xa4fcu, 0x9712u)) {
        const uint16_t saved = W1C_CALL(w1c_get_current_context_g3)();
        const uint16_t at = get16(top, 0);

        put16(top, 0, (uint16_t)(at + 2u));
        put16(slots, (uint16_t)(at - W1C_ADDR(0xa4d4u, 0x96eau)), saved);
    } else {
        W1C_CALL(w1c_diagnostic_g3)(W1C_ADDR(0x861du, 0x7aebu));
        put16(top, 0, (uint16_t)(get16(top, 0) + 2u));
    }
    (void)W1C_CALL(w1c_set_current_context_g3)(context);
}
