#include <stdint.h>

#include "block_words.h"
#include "hooks_r6g1.h"

/* 11a6:0032. Release the planes of the two retail pictures the start-up flagged as loaded: the picture at
   ds:04ec when the word at ds:02ea is 1, then the one at ds:04b0 when the word at ds:02e8 is 1 (3845:094e).
   `flags` is the DGROUP block from ds:02e8 (words 02e8 and 02ea). */
void w1_release_flagged_picture_planes(const uint8_t *flags, uint8_t *picture_04b0, uint8_t *picture_04ec)
{
    if (w1b_word(flags, 0x02e8u, 0x02eau) == 1) {
        W1C_CALL(w1c_release_picture_planes_g1)(picture_04ec);
    }
    if (w1b_word(flags, 0x02e8u, 0x02e8u) == 1) {
        W1C_CALL(w1c_release_picture_planes_g1)(picture_04b0);
    }
}
