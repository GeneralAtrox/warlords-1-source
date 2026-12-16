#include <stdint.h>
#include "block_edition.h"

#include "block_hooks.h"
#include "block_words.h"

/* City records, faction counters and the near-pointer list. */

uint16_t w1_find_city_footprint(int16_t x, int16_t y, const uint8_t *cities)
{
    for (int16_t city = 79; city >= 0; --city) {
        const uint16_t offset = (uint16_t)((uint16_t)city * 100u);
        const uint8_t *record = cities + offset;
        const uint16_t city_x = (uint16_t)((uint16_t)record[0] | ((uint16_t)record[1] << 8));
        if (city_x != (uint16_t)x && (uint16_t)(city_x + 1u) != (uint16_t)x) {
            continue;
        }

        const uint16_t city_y = (uint16_t)((uint16_t)record[2] | ((uint16_t)record[3] << 8));
        if (city_y == (uint16_t)y || (uint16_t)(city_y + 1u) == (uint16_t)y) {
            return (uint16_t)(W1C_ADDR(0x4632u, 0x3a90u) + offset);
        }
    }
    return 0;
}

uint16_t w1_decrement_counters_for_factions_under_25_cities(const uint8_t *city_counts, const uint8_t *round_number, uint8_t *counters)
{
    const uint16_t round_bits = (uint16_t)((uint16_t)round_number[0] | ((uint16_t)round_number[1] << 8));
    const int32_t round = (int32_t)round_bits - (round_bits >= 0x8000u ? 65536L : 0L);
    if (round % 15 != 0) {
        return 1;
    }

    for (int16_t row = 7; row >= 0; --row) {
        for (int16_t column = 7; column >= 0; --column) {
            const uint8_t *count = city_counts + column * 2;
            const uint16_t city_count = (uint16_t)((uint16_t)count[0] | ((uint16_t)count[1] << 8));
            if (city_count < 25u || city_count >= 0x8000u) {
                uint8_t *counter = counters + row * 16 + column * 2;
                const uint16_t old_value = (uint16_t)((uint16_t)counter[0] | ((uint16_t)counter[1] << 8));
                uint16_t value = (uint16_t)(old_value - 1u);
                if (value >= 0x8000u) {
                    value = 0;
                }
                counter[0] = (uint8_t)value;
                counter[1] = (uint8_t)(value >> 8);
            }
        }
    }
    return 1;
}

/* 349e:00f8. A near-pointer list: header words count, tail, head; a node's words are payload, previous, next.
   The node and its payload go back to the near heap through the original's free (39e5:1d0a). The block is
   the DGROUP bytes from `anchor` that hold the list, its nodes and their heap headers. */
W1C_CALLEE_HOOK(void, w1c_free_near_heap_block, (uint16_t block))

void w1_remove_list_node(uint16_t list, uint16_t node, uint8_t *mem)
{
    const uint16_t anchor = 0xc000u;
    uint16_t payload = w1b_word(mem, anchor, node);
    uint16_t previous = w1b_word(mem, anchor, (uint16_t)(node + 2u));
    uint16_t next = w1b_word(mem, anchor, (uint16_t)(node + 4u));

    w1b_put(mem, anchor, (uint16_t)((next ? next : list) + 2u), previous);
    w1b_put(mem, anchor, (uint16_t)((previous ? previous : list) + 4u), next);
    W1C_CALL(w1c_free_near_heap_block)(payload);
    W1C_CALL(w1c_free_near_heap_block)(node);
    w1b_put(mem, anchor, list, (uint16_t)(w1b_word(mem, anchor, list) - 1u));
}
