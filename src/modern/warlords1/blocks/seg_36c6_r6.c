#include <stdint.h>
#include "block_edition.h"

#include "block_io.h"
#include "block_words.h"
#include "hooks_r6_g3.h"

/* Picture storage allocator in DGROUP (segment 36c6). A descriptor is ten bytes: +0 next, +2 previous, +4 in use
   (pool flag), +5 free, +6 start, +8 length. The descriptors live in the pool at ds:a508..a5cf, the block cursor is
   the word at ds:a506. */

static uint16_t get16(const uint8_t *p, uint16_t at)
{
    return (uint16_t)((uint16_t)p[at] | ((uint16_t)p[at + 1u] << 8));
}

static void put16(uint8_t *p, uint16_t at, uint16_t value)
{
    p[at] = (uint8_t)value;
    p[at + 1u] = (uint8_t)(value >> 8);
}

/* 36c6:000e. Start the allocator: take a descriptor, link it to itself both ways, make it the cursor, mark it free
   and give it the start and length. */
void w1_initialize_picture_storage_allocator(int16_t start, int16_t length, uint8_t *cursor)
{
    const uint16_t offset = W1C_CALL(w1c_acquire_picture_descriptor_g3)();
    uint8_t *descriptor = (uint8_t *)w1_near_pointer(offset);

    w1b_put(cursor, 0xa506u, 0xa506u, offset);
    put16(descriptor, 0, offset);
    put16(descriptor, 2, offset);
    descriptor[5] = 1;
    put16(descriptor, 6, (uint16_t)start);
    put16(descriptor, 8, (uint16_t)length);
}

/* 36c6:003a. Allocate `size` bytes of picture storage (size / 8 + 1 units): first free block that fits, going round
   the ring from the cursor's successor; more than eight units left over splits off the high end. Returns the start,
   0 when the allocator is not started or nothing fits. */
int16_t w1_allocate_picture_storage(uint16_t size, uint8_t *cursor)
{
    uint16_t last = w1b_word(cursor, 0xa506u, 0xa506u);
    uint16_t units, current;

    if (last == 0) {
        return 0;
    }
    units = (uint16_t)((size >> 3) + 1u);
    current = get16((const uint8_t *)w1_near_pointer(last), 0);
    for (;;) {
        uint8_t *node = (uint8_t *)w1_near_pointer(current);

        if (node[5] != 0 && units <= get16(node, 8)) {
            if ((uint16_t)(get16(node, 8) - units) > 8u) {
                const uint16_t split = W1C_CALL(w1c_acquire_picture_descriptor_g3)();
                const uint16_t next = get16(node, 0);
                uint8_t *fresh = (uint8_t *)w1_near_pointer(split);

                put16((uint8_t *)w1_near_pointer(next), 2, split);
                put16(fresh, 0, next);
                put16(fresh, 2, current);
                put16(node, 0, split);
                put16(node, 8, (uint16_t)(get16(node, 8) - units));
                put16(fresh, 8, units);
                put16(fresh, 6, (uint16_t)(get16(node, 6) + get16(node, 8)));
                node = fresh;
            }
            node[5] = 0;
            w1b_put(cursor, 0xa506u, 0xa506u, last);
            return (int16_t)get16(node, 6);
        }
        if (node[5] != 0) {
            last = current;
        }
        if (current == w1b_word(cursor, 0xa506u, 0xa506u)) {
            return 0;
        }
        current = get16(node, 0);
    }
}

/* 36c6:00e0. Free the used block that starts at `start`: find it round the ring (the diagnostic 352b:0040 is called
   each time the walk passes the cursor block, then the walk goes on), merge it with a free predecessor that starts
   lower and a free successor that starts higher (their descriptors go back to the pool), mark it free and make it the
   cursor. Returns 1, or 0 when the allocator is not started. */
uint16_t w1_free_picture_storage(int16_t start, uint8_t *cursor)
{
    uint16_t current = w1b_word(cursor, 0xa506u, 0xa506u);
    uint8_t *node;
    uint16_t neighbour;
    uint8_t *other;

    if (current == 0) {
        return 0;
    }
    current = get16((const uint8_t *)w1_near_pointer(current), 0);
    node = (uint8_t *)w1_near_pointer(current);
    while (node[5] != 0 || get16(node, 6) != (uint16_t)start) {
        if (current == w1b_word(cursor, 0xa506u, 0xa506u)) {
            W1C_CALL(w1c_diagnostic_g3)(W1C_ADDR(0x8720u, 0x7be6u));
        }
        current = get16(node, 0);
        node = (uint8_t *)w1_near_pointer(current);
    }

    neighbour = get16(node, 2);
    other = (uint8_t *)w1_near_pointer(neighbour);
    if (other[5] != 0 && get16(other, 6) < get16(node, 6)) {
        const uint16_t next = get16(node, 0);

        put16(other, 8, (uint16_t)(get16(other, 8) + get16(node, 8)));
        put16(other, 0, next);
        put16((uint8_t *)w1_near_pointer(next), 2, neighbour);
        W1C_CALL(w1c_release_picture_descriptor_g3)(current);
        current = neighbour;
        node = other;
    }
    neighbour = get16(node, 0);
    other = (uint8_t *)w1_near_pointer(neighbour);
    if (other[5] != 0 && get16(node, 6) < get16(other, 6)) {
        const uint16_t next = get16(other, 0);

        put16(node, 8, (uint16_t)(get16(node, 8) + get16(other, 8)));
        put16(node, 0, next);
        put16((uint8_t *)w1_near_pointer(next), 2, current);
        W1C_CALL(w1c_release_picture_descriptor_g3)(neighbour);
    }
    node[5] = 1;
    w1b_put(cursor, 0xa506u, 0xa506u, current);
    return 1;
}

/* 36c6:019a. Take a descriptor from the pool: scan the ten-byte records from the cursor (ds:8744), wrapping past
   a5c6 to a508, for one whose pool flag (+4) is clear; mark it used, advance the cursor past it and return it.
   Passing the record before the start's slot calls the diagnostic (352b:0040) and carries on. `pool` is the
   block from a508. */
uint16_t w1_acquire_picture_storage_descriptor(uint8_t *cursor, uint8_t *pool)
{
    uint16_t candidate = w1b_word(cursor, W1C_ADDR(0x8744u, 0x7c0au), W1C_ADDR(0x8744u, 0x7c0au));
    uint16_t stop = (uint16_t)(candidate - 10u);

    if (stop < W1C_ADDR(0xa508u, 0x971eu)) {
        stop = W1C_ADDR(0xa5c6u, 0x97dcu);
    }
    for (;;) {
        uint8_t *flag;

        if (candidate > W1C_ADDR(0xa5c6u, 0x97dcu)) {
            candidate = W1C_ADDR(0xa508u, 0x971eu);
        }
        flag = pool + ((int32_t)(uint16_t)(candidate + 4u) - W1C_ADDR(0xa508L, 0x971eL));
        if (*flag == 0) {
            *flag = 1;
            w1b_put(cursor, W1C_ADDR(0x8744u, 0x7c0au), W1C_ADDR(0x8744u, 0x7c0au), (uint16_t)(candidate + 10u));
            return candidate;
        }
        if (candidate == stop) {
            W1C_CALL(w1c_diagnostic_g3)(W1C_ADDR(0x872fu, 0x7bf5u));
        }
        candidate = (uint16_t)(candidate + 10u);
    }
}
