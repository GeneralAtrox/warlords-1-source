#include <stdint.h>

#include "block_io.h"
#include "block_words.h"
#include "hooks_r6_g3.h"

/* DOS launch set-up and the run-time diagnostic (segment 352b). */

/* 352b:0000. Launch set-up: the default drawing context (34b7:000e) and 3552:0358 (nothing), then, with the display
   mode word (ds:8712) set, the picture storage allocator is started (36c6:000e) over the video record at the near
   offset in ds:8916: its words +2 and +6 multiply (16 bits) to the plane size, the start is word +8 plus size / 16 and
   the length minus size / 16. */
void w1_run_dos_launch_setup(const uint8_t *mode, const uint8_t *record_cell)
{
    W1C_CALL(w1c_init_drawing_default_g3)();
    W1C_CALL(w1c_window_nothing_g3)();
    if (w1b_word(mode, 0x8712u, 0x8712u) != 0) {
        const uint8_t *record = (const uint8_t *)w1_near_pointer(w1b_word(record_cell, 0x8916u, 0x8916u));
        const uint16_t size = (uint16_t)(w1b_word(record, 0, 2) * w1b_word(record, 0, 6));

        W1C_CALL(w1c_launch_storage_g3)((uint16_t)(w1b_word(record, 0, 8) + (size >> 4)),
                                        (uint16_t)((uint16_t)(0u - size) >> 4));
    }
}

