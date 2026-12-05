#include <stdint.h>

#include "block_hooks.h"
#include "block_words.h"

/* 349e:0152. Clears a near-pointer list: the header words are count, tail, head, and each node's words are
   payload, previous, next. The walk starts at the tail and follows the previous links, freeing every payload
   and node through the original's near-heap free (39e5:1d0a, hooked in city_lists.c). Then the header is zeroed.
   The block is the DGROUP bytes from 0xc000 holding the list header, its nodes and their heap headers. */
W1C_CALLEE(void, w1c_free_near_heap_block, (uint16_t block));

void w1_clear_list(uint16_t list, uint8_t *mem)
{
    const uint16_t anchor = 0xc000u;
    uint16_t node = w1b_word(mem, anchor, (uint16_t)(list + 2u));

    while (node != 0) {
        const uint16_t previous = w1b_word(mem, anchor, (uint16_t)(node + 2u));
        W1C_CALL(w1c_free_near_heap_block)(w1b_word(mem, anchor, node));
        W1C_CALL(w1c_free_near_heap_block)(node);
        node = previous;
    }
    w1b_put(mem, anchor, (uint16_t)(list + 4u), 0);
    w1b_put(mem, anchor, (uint16_t)(list + 2u), 0);
    w1b_put(mem, anchor, list, 0);
}
