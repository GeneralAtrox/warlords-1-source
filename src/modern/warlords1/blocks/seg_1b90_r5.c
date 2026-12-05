#include <stdint.h>

#include "block_words.h"
#include "hooks_r5_g2.h"

/* Board marker drawing (segment 1b90). */

/* 1b90:0caa. Put back the 32 by 9 background saved at the strategic focus marker: one blit (ds:a6b0) of picture
   340ch rectangle (0, 0, 32, 9) to the screen picture 880eh at x = (ae26 * 2 + 19bh) with the low three bits
   cleared, y = ae28 + 7. `focus` is the DGROUP block from 0xae26 (the two focus words ae26 and ae28). */
int16_t w1_erase_strategic_focus_marker(const uint8_t *focus)
{
    W1C_CALL(w1c_blit_g2)(0x340c, 0, 0, 0x20, 9, 0x880e,
                          (uint16_t)((uint16_t)(w1b_word(focus, 0xae26u, 0xae26u) * 2u + 0x19bu) & 0xfff8u),
                          (uint16_t)(w1b_word(focus, 0xae26u, 0xae28u) + 7u));
    return 1;
}
