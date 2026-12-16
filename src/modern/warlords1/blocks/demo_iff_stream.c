#include <stdint.h>

#include "block_hooks.h"
#include "block_io.h"
#include "demo_iff.h"

/* Demo 1.02 IFF stream contexts (segment 2fac): open, enter, leave, skip and read chunks. Statuses are longs:
   -1 end of group, -3 DOS error, -4 not IFF, -5 bad handle, -6 bad count, -8 chunk too short, -9 bad form. */

W1C_CALLEE_HOOK(int32_t, w1c_demo_iff_lseek, (int16_t handle, int32_t offset, int16_t origin))
W1C_CALLEE_HOOK(int16_t, w1c_demo_iff_read, (int16_t handle, uint8_t *buffer, uint16_t count))
W1C_CALLEE_HOOK(int32_t, w1c_demo_iff_skip, (uint8_t *context, int32_t count))
W1C_CALLEE_HOOK(void, w1c_demo_iff_swap, (uint8_t *value))
W1C_CALLEE_HOOK(int32_t, w1c_demo_iff_read_bytes, (uint8_t *context, uint8_t *buffer, int32_t count))

static int32_t add_long(int32_t a, int32_t b)
{
    return (int32_t)((uint32_t)a + (uint32_t)b);
}

static int32_t sub_long(int32_t a, int32_t b)
{
    return (int32_t)((uint32_t)a - (uint32_t)b);
}

/* 2fac:2cc6 (98 bytes): reverses the four bytes of a long in place (an IFF big-endian size), one byte at a
   time through the run-time's long shifts. */
void w1_demo_swap_iff_long(uint8_t *value)
{
    uint32_t source = (uint32_t)w1_iff_long(value, 0);
    uint32_t result = 0;
    int16_t i;

    for (i = 0; i < 4; i++) {
        result |= source & 0xffu;
        if (i < 3) {
            result <<= 8;
            source >>= 8;
        }
    }
    w1_iff_put_long(value, 0, (int32_t)result);
}

/* 2fac:2d28 (124 bytes): segment:offset plus a long, normalised: the new segment is the 20-bit address over 16,
   the new offset its low four bits. Returns segment:offset as DX:AX. */
uint32_t w1_demo_normalize_far_pointer(uint16_t offset, uint16_t segment, int32_t delta)
{
    uint32_t linear = ((uint32_t)segment << 4) + offset + (uint32_t)delta;
    uint32_t paragraph = linear >> 4;
    uint32_t rest = linear - (paragraph << 4);

    return ((uint32_t)(uint16_t)paragraph << 16) + rest;
}

/* 2fac:2da4 (182 bytes): the file-level context for `handle`: clears it, keeps the client, measures the file
   by seeking to its end and back. -5 for a handle <= 0, -3 for a negative size, -4 below eight bytes. */
int32_t w1_demo_open_iff_stream(int16_t handle, uint8_t *context, uint16_t client)
{
    int32_t bound;

    w1_iff_put_word(context, W1_IFF_PARENT, 0);
    w1_iff_put_word(context, W1_IFF_CLIENT, client);
    w1_iff_put_word(context, W1_IFF_FILE, (uint16_t)handle);
    w1_iff_put_long(context, W1_IFF_POSITION, 0);
    w1_iff_put_long(context, W1_IFF_TYPE, 0);
    w1_iff_put_long(context, W1_IFF_ID, 0);
    w1_iff_put_long(context, W1_IFF_DONE, 0);
    w1_iff_put_long(context, W1_IFF_SIZE, 0);
    if (handle <= 0) {
        return -5;
    }
    W1C_CALL(w1c_demo_iff_lseek)(handle, 0, 2);
    bound = W1C_CALL(w1c_demo_iff_lseek)(handle, 0, 1);
    w1_iff_put_long(context, W1_IFF_BOUND, bound);
    if (bound < 0) {
        return -3;
    }
    W1C_CALL(w1c_demo_iff_lseek)(handle, 0, 0);
    return bound < 8 ? -4 : 0;
}

/* 2fac:2e5c (146 bytes): a context for the chunk `parent` (a near pointer) is in: same file and client, bounded
   by the rest of that chunk. -9 when the bound is odd or passes the parent's. */
int32_t w1_demo_open_iff_child(uint16_t parent, uint8_t *child)
{
    const uint8_t *outer = (const uint8_t *)w1_near_pointer(parent);
    int32_t bound;

    w1_iff_put_word(child, W1_IFF_PARENT, parent);
    w1_iff_put_word(child, W1_IFF_CLIENT, w1_iff_word(outer, W1_IFF_CLIENT));
    w1_iff_put_word(child, W1_IFF_FILE, w1_iff_word(outer, W1_IFF_FILE));
    w1_iff_put_long(child, W1_IFF_POSITION, w1_iff_long(outer, W1_IFF_POSITION));
    bound = sub_long(add_long(w1_iff_long(outer, W1_IFF_SIZE), w1_iff_long(outer, W1_IFF_POSITION)),
                     w1_iff_long(outer, W1_IFF_DONE));
    w1_iff_put_long(child, W1_IFF_BOUND, bound);
    w1_iff_put_long(child, W1_IFF_TYPE, 0);
    w1_iff_put_long(child, W1_IFF_ID, 0);
    w1_iff_put_long(child, W1_IFF_DONE, 0);
    w1_iff_put_long(child, W1_IFF_SIZE, 0);
    if (bound > w1_iff_long(outer, W1_IFF_BOUND) || (bound & 1) != 0) {
        return -9;
    }
    return 0;
}

/* 2fac:2eee (63 bytes): leaving a context: the parent counts what the child consumed as read from its chunk
   and takes the child's position. Always 0. */
int32_t w1_demo_close_iff_context(uint8_t *context)
{
    uint16_t parent = w1_iff_word(context, W1_IFF_PARENT);

    if (parent != 0) {
        uint8_t *outer = (uint8_t *)w1_near_pointer(parent);
        int32_t position = w1_iff_long(context, W1_IFF_POSITION);

        w1_iff_put_long(outer, W1_IFF_DONE, add_long(w1_iff_long(outer, W1_IFF_DONE),
                                                     sub_long(position, w1_iff_long(outer, W1_IFF_POSITION))));
        w1_iff_put_long(outer, W1_IFF_POSITION, position);
    }
    return 0;
}

/* 2fac:2f2e (97 bytes): seeks `count` bytes forward when it is positive and counts them; -9 when the seek
   fails. */
int32_t w1_demo_skip_iff_bytes(uint8_t *context, int32_t count)
{
    if (count > 0) {
        if (W1C_CALL(w1c_demo_iff_lseek)((int16_t)w1_iff_word(context, W1_IFF_FILE), count, 1) == -1) {
            return -9;
        }
        w1_iff_put_long(context, W1_IFF_POSITION, add_long(w1_iff_long(context, W1_IFF_POSITION), count));
    }
    return 0;
}

/* 2fac:315a (153 bytes): reads `count` bytes of the current chunk (the low word goes to DOS). -6 for a negative
   count, -8 past the chunk, -3 on a DOS error, -9 at end of file; else both counters advance by count. */
int32_t w1_demo_read_iff_bytes(uint8_t *context, uint8_t *buffer, int32_t count)
{
    int16_t got;

    if (count < 0) {
        return -6;
    }
    if (sub_long(w1_iff_long(context, W1_IFF_SIZE), w1_iff_long(context, W1_IFF_DONE)) < count) {
        return -8;
    }
    if (count > 0) {
        got = W1C_CALL(w1c_demo_iff_read)((int16_t)w1_iff_word(context, W1_IFF_FILE), buffer, (uint16_t)count);
        if (got == -1) {
            return -3;
        }
        if (got == 0) {
            return -9;
        }
        w1_iff_put_long(context, W1_IFF_POSITION, add_long(w1_iff_long(context, W1_IFF_POSITION), count));
        w1_iff_put_long(context, W1_IFF_DONE, add_long(w1_iff_long(context, W1_IFF_DONE), count));
    }
    return 0;
}

static int is_group(int32_t id)
{
    return id == W1_IFF_LIST || id == W1_IFF_FORM || id == W1_IFF_CAT;
}

/* 2fac:2f90 (451 bytes): skips the rest of the current chunk (padded to even) and reads the next header. The
   identifier (or status) is stored and returned: -1 when the group is used up, -9 for a short tail, a bad
   identifier or a size past the group, -3/-9 when the read fails, -4 for a file-level chunk that is not LIST,
   FORM or CAT. A group chunk also reads its four-byte type. */
int32_t w1_demo_next_iff_chunk(uint8_t *context)
{
    int32_t size = w1_iff_long(context, W1_IFF_SIZE);
    int32_t result, remaining, id;
    int16_t got;

    result = W1C_CALL(w1c_demo_iff_skip)(context, sub_long(add_long(size & 1, size), w1_iff_long(context, W1_IFF_DONE)));
    if (result != 0) {
        return result;
    }
    w1_iff_put_long(context, W1_IFF_ID, -9);
    w1_iff_put_long(context, W1_IFF_TYPE, 0);
    w1_iff_put_long(context, W1_IFF_DONE, 0);
    remaining = sub_long(w1_iff_long(context, W1_IFF_BOUND), w1_iff_long(context, W1_IFF_POSITION));
    if (remaining == 0) {
        w1_iff_put_long(context, W1_IFF_SIZE, 0);
        w1_iff_put_long(context, W1_IFF_ID, -1);
        return -1;
    }
    if (remaining < 8) {
        w1_iff_put_long(context, W1_IFF_SIZE, remaining);
        return -9;
    }
    got = W1C_CALL(w1c_demo_iff_read)((int16_t)w1_iff_word(context, W1_IFF_FILE), context + W1_IFF_ID, 8);
    if (got == -1 || got == 0) {
        w1_iff_put_long(context, W1_IFF_ID, got == -1 ? -3 : -9);
        return got == -1 ? -3 : -9;
    }
    W1C_CALL(w1c_demo_iff_swap)(context + W1_IFF_SIZE);
    id = w1_iff_long(context, W1_IFF_ID);
    if (w1_iff_word(context, W1_IFF_PARENT) == 0 && !is_group(id)) {
        w1_iff_put_long(context, W1_IFF_ID, -4);
        return -4;
    }
    w1_iff_put_long(context, W1_IFF_POSITION, add_long(w1_iff_long(context, W1_IFF_POSITION), 8));
    remaining = sub_long(remaining, 8);
    size = w1_iff_long(context, W1_IFF_SIZE);
    if (id > 0 && (size < 0 || size > remaining)) {
        w1_iff_put_long(context, W1_IFF_SIZE, remaining);
    }
    if (id <= 0 || size < 0 || size > remaining) {
        w1_iff_put_long(context, W1_IFF_ID, -9);
        return -9;
    }
    if (is_group(id) || id == W1_IFF_PROP) {
        result = W1C_CALL(w1c_demo_iff_read_bytes)(context, context + W1_IFF_TYPE, 4);
        if (result != 0) {
            w1_iff_put_long(context, W1_IFF_ID, result);
        }
    }
    return w1_iff_long(context, W1_IFF_ID);
}
