#include <stdint.h>
#include "block_edition.h"

#include "block_words.h"

/* 36c6:01f6. Releases a picture storage descriptor: clears its in-use byte (+4) and moves the pool cursor
   (DGROUP 0x8744) to it, so the next acquire reuses it. `pool` is the DGROUP block from 0x8744 that holds the
   cursor and the descriptors. */
void w1_release_picture_storage_descriptor(uint16_t descriptor, uint8_t *pool)
{
    const uint16_t cursor = W1C_ADDR(0x8744u, 0x7c0au);

    pool[(int32_t)(uint16_t)(descriptor + 4u) - (int32_t)cursor] = 0;
    w1b_put(pool, cursor, cursor, descriptor);
}
