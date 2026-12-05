#include <stdint.h>

#include "block_io.h"
#include "hooks_r6_g3.h"

/* Near-pointer lists (segment 349e). */

/* 349e:000e. Append a node with a `size`-byte payload to the list (349e:004c, original) and copy `size` bytes from
   `source` into the payload (words, then a last odd byte). Returns the node, or 0 when the allocation failed.
   `list` is the list header's near offset. */
uint16_t w1_append_list_payload(uint16_t list, const uint8_t *source, uint16_t size)
{
    const uint16_t node_offset = W1C_CALL(w1c_allocate_list_tail_g3)(list, size);

    if (node_offset != 0) {
        const uint8_t *node = (const uint8_t *)w1_near_pointer(node_offset);
        const uint16_t payload_offset = (uint16_t)((uint16_t)node[0] | ((uint16_t)node[1] << 8));
        uint8_t *destination = (uint8_t *)w1_near_pointer(payload_offset);
        uint16_t words;

        for (words = (uint16_t)(size >> 1); words != 0; --words) {
            destination[0] = source[0];
            destination[1] = source[1];
            source += 2;
            destination += 2;
        }
        if ((size & 1u) != 0) {
            *destination = *source;
        }
    }
    return node_offset;
}
