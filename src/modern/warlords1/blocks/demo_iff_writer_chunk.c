#include <stdint.h>

#include "block_hooks.h"
#include "block_io.h"
#include "demo_iff_writer.h"

/* Demo 1.02 IFF writer: chunk headers, chunk data, chunk ends and closing a group (demo_iff_writer.h has the
   group context layout). */

W1C_CALLEE_HOOK(void, w1c_iffw_swap_long, (uint8_t *value))
W1C_CALLEE_HOOK(int16_t, w1c_iffw_write, (int16_t handle, uint8_t *buffer, uint16_t count))
W1C_CALLEE_HOOK(int32_t, w1c_iffw_lseek, (int16_t handle, int32_t offset, int16_t origin))
W1C_CALLEE_HOOK(int32_t, w1c_iffw_put_chunk_header, (uint8_t *context, int32_t id, int32_t size))
W1C_CALLEE_HOOK(int32_t, w1c_iffw_write_bytes, (uint8_t *context, uint8_t *data, int32_t count))
W1C_CALLEE_HOOK(int32_t, w1c_iffw_put_chunk_end, (uint8_t *context))
W1C_CALLEE_HOOK(int32_t, w1c_iffw_close_group, (uint8_t *context))

/* 2fac:4314 (274 bytes): open a chunk. Refuses (-6) when a chunk is already open, when the id is not positive, at
   the file's top level unless the id is FORM, LIST or CAT  at position 0, for a negative known size, or when the
   8-byte header plus a known size would pass the bound. Otherwise stores id and size, clears the count, writes
   the 8-byte header with the size big-endian, and advances the position by 8. */
int32_t w1_demo_put_iff_chunk_header(uint8_t *context, int32_t id, int32_t size)
{
    uint32_t need = 8u;

    if (w1_iffw_long(context + W1_IFFW_CHUNK_ID) != 0u || id <= 0) {
        return W1_IFFW_CLIENT_ERROR;
    }
    if (w1_iffw_word(context) == 0u) {
        if ((uint32_t)id != 0x4d524f46u && (uint32_t)id != 0x5453494cu && (uint32_t)id != 0x20544143u) {
            return W1_IFFW_CLIENT_ERROR;
        }
        if (w1_iffw_long(context + W1_IFFW_POSITION) != 0u) {
            return W1_IFFW_CLIENT_ERROR;
        }
    }
    if ((uint32_t)size != W1_IFFW_UNKNOWN) {
        if (size < 0) {
            return W1_IFFW_CLIENT_ERROR;
        }
        need += (uint32_t)size;
    }
    if (w1_iffw_long(context + W1_IFFW_BOUND) != W1_IFFW_UNKNOWN) {
        int32_t end = (int32_t)(w1_iffw_long(context + W1_IFFW_POSITION) + need);
        if (end > (int32_t)w1_iffw_long(context + W1_IFFW_BOUND)) {
            return W1_IFFW_CLIENT_ERROR;
        }
    }
    w1_iffw_put_long(context + W1_IFFW_CHUNK_ID, (uint32_t)id);
    w1_iffw_put_long(context + W1_IFFW_CHUNK_SIZE, (uint32_t)size);
    w1_iffw_put_long(context + W1_IFFW_WRITTEN, 0u);
    W1C_CALL(w1c_iffw_swap_long)(context + W1_IFFW_CHUNK_SIZE);
    W1C_CALL(w1c_iffw_write)((int16_t)w1_iffw_word(context + W1_IFFW_FILE), context + W1_IFFW_CHUNK_ID, 8u);
    W1C_CALL(w1c_iffw_swap_long)(context + W1_IFFW_CHUNK_SIZE);
    w1_iffw_put_long(context + W1_IFFW_POSITION, w1_iffw_long(context + W1_IFFW_POSITION) + 8u);
    return 0;
}

/* 2fac:4428 (172 bytes): write count bytes into the open chunk. Refuses (-6) with no chunk open, a negative count,
   or when the bytes would pass the bound or a known chunk size; -3 when write() stores fewer bytes (it is given
   the count's low word). Advances the chunk count and the position. */
int32_t w1_demo_write_iff_bytes(uint8_t *context, uint8_t *data, int32_t count)
{
    uint16_t written;

    if (w1_iffw_long(context + W1_IFFW_CHUNK_ID) == 0u || count < 0) {
        return W1_IFFW_CLIENT_ERROR;
    }
    if (w1_iffw_long(context + W1_IFFW_BOUND) != W1_IFFW_UNKNOWN) {
        int32_t end = (int32_t)(w1_iffw_long(context + W1_IFFW_POSITION) + (uint32_t)count);
        if (end > (int32_t)w1_iffw_long(context + W1_IFFW_BOUND)) {
            return W1_IFFW_CLIENT_ERROR;
        }
    }
    if (w1_iffw_long(context + W1_IFFW_CHUNK_SIZE) != W1_IFFW_UNKNOWN) {
        int32_t end = (int32_t)(w1_iffw_long(context + W1_IFFW_WRITTEN) + (uint32_t)count);
        if (end > (int32_t)w1_iffw_long(context + W1_IFFW_CHUNK_SIZE)) {
            return W1_IFFW_CLIENT_ERROR;
        }
    }
    written = (uint16_t)W1C_CALL(w1c_iffw_write)((int16_t)w1_iffw_word(context + W1_IFFW_FILE), data,
                                                 (uint16_t)count);
    if ((uint32_t)written != (uint32_t)count) {
        return W1_IFFW_DOS_ERROR;
    }
    w1_iffw_put_long(context + W1_IFFW_WRITTEN, w1_iffw_long(context + W1_IFFW_WRITTEN) + (uint32_t)count);
    w1_iffw_put_long(context + W1_IFFW_POSITION, w1_iffw_long(context + W1_IFFW_POSITION) + (uint32_t)count);
    return 0;
}

/* 2fac:44d6 (263 bytes): close the open chunk. A chunk of unknown size gets its size: seek back over the data and
   the size field, write the count big-endian, seek forward again (-3 on any failure). A known size must equal
   the count (-6 otherwise). An odd count gets one zero pad byte (position + 1). Then id, size and count are 0. */
int32_t w1_demo_put_iff_chunk_end(uint8_t *context)
{
    uint8_t pad[2] = {0u, 0u};
    int16_t handle = (int16_t)w1_iffw_word(context + W1_IFFW_FILE);
    uint32_t written = w1_iffw_long(context + W1_IFFW_WRITTEN);

    if (w1_iffw_long(context + W1_IFFW_CHUNK_ID) == 0u) {
        return W1_IFFW_CLIENT_ERROR;
    }
    if (w1_iffw_long(context + W1_IFFW_CHUNK_SIZE) == W1_IFFW_UNKNOWN) {
        if (W1C_CALL(w1c_iffw_lseek)(handle, (int32_t)(0u - (written + 4u)), 1) < 0) {
            return W1_IFFW_DOS_ERROR;
        }
        W1C_CALL(w1c_iffw_swap_long)(context + W1_IFFW_WRITTEN);
        if (W1C_CALL(w1c_iffw_write)(handle, context + W1_IFFW_WRITTEN, 4u) != 4) {
            W1C_CALL(w1c_iffw_swap_long)(context + W1_IFFW_WRITTEN);
            return W1_IFFW_DOS_ERROR;
        }
        W1C_CALL(w1c_iffw_swap_long)(context + W1_IFFW_WRITTEN);
        if (W1C_CALL(w1c_iffw_lseek)(handle, (int32_t)written, 1) < 0) {
            return W1_IFFW_DOS_ERROR;
        }
    } else if (w1_iffw_long(context + W1_IFFW_CHUNK_SIZE) != written) {
        return W1_IFFW_CLIENT_ERROR;
    }
    if ((written & 1u) != 0u) {
        if (W1C_CALL(w1c_iffw_write)(handle, pad, 1u) < 0) {
            return W1_IFFW_DOS_ERROR;
        }
        w1_iffw_put_long(context + W1_IFFW_POSITION, w1_iffw_long(context + W1_IFFW_POSITION) + 1u);
    }
    w1_iffw_put_long(context + W1_IFFW_CHUNK_ID, 0u);
    w1_iffw_put_long(context + W1_IFFW_WRITTEN, 0u);
    w1_iffw_put_long(context + W1_IFFW_CHUNK_SIZE, 0u);
    return 0;
}

/* 2fac:4288 (140 bytes): a whole chunk of known size: header, data, end. A size of 80000001h (not yet known) is
   refused (-6); the first failure is the result. */
int32_t w1_demo_put_iff_chunk(uint8_t *context, int32_t id, int32_t size, uint8_t *data)
{
    int32_t result = 0;

    if ((uint32_t)size == W1_IFFW_UNKNOWN) {
        result = W1_IFFW_CLIENT_ERROR;
    }
    if (result == 0) {
        result = W1C_CALL(w1c_iffw_put_chunk_header)(context, id, size);
    }
    if (result == 0) {
        result = W1C_CALL(w1c_iffw_write_bytes)(context, data, size);
    }
    if (result == 0) {
        result = W1C_CALL(w1c_iffw_put_chunk_end)(context);
    }
    return result;
}

/* 2fac:4208 (72 bytes): close a group context. Refuses (-6) while a chunk is open. A parent context takes the
   child's progress: its chunk count grows by the child's position minus its own, and its position becomes the
   child's. */
int32_t w1_demo_close_iff_group(uint8_t *context)
{
    uint16_t parent_offset;

    if (w1_iffw_long(context + W1_IFFW_CHUNK_ID) != 0u) {
        return W1_IFFW_CLIENT_ERROR;
    }
    parent_offset = w1_iffw_word(context);
    if (parent_offset != 0u) {
        uint8_t *parent = (uint8_t *)w1_near_pointer(parent_offset);
        uint32_t delta = w1_iffw_long(context + W1_IFFW_POSITION) - w1_iffw_long(parent + W1_IFFW_POSITION);
        w1_iffw_put_long(parent + W1_IFFW_WRITTEN, w1_iffw_long(parent + W1_IFFW_WRITTEN) + delta);
        w1_iffw_put_long(parent + W1_IFFW_POSITION, w1_iffw_long(context + W1_IFFW_POSITION));
    }
    return 0;
}

/* 2fac:4250 (55 bytes): end a group: close it (4208), then end the chunk its parent has open (44d6). */
int32_t w1_demo_end_iff_group(uint8_t *context)
{
    uint8_t *parent = (uint8_t *)w1_near_pointer(w1_iffw_word(context));
    int32_t result = W1C_CALL(w1c_iffw_close_group)(context);

    if (result == 0) {
        result = W1C_CALL(w1c_iffw_put_chunk_end)(parent);
    }
    return result;
}
