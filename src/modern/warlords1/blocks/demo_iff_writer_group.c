#include <stdint.h>

#include "block_hooks.h"
#include "block_io.h"
#include "demo_iff_writer.h"

/* Demo 1.02 IFF writer: opening the file's context and the group contexts inside it (demo_iff_writer.h has the
   group context layout). */

W1C_CALLEE_HOOK(int32_t, w1c_iffw_open_subgroup, (uint8_t *parent, uint8_t *child))

/* 2fac:4042 (135 bytes): start writing a file. The context gets no parent, the handle, position 0, the bound, and
   no open chunk (id, size and count 0; the subtype is left as it was). Then lseek(handle, 0, SEEK_SET): a
   negative result is -3; an odd bound other than 80000001h is -6. */
int32_t w1_demo_open_iff_writer(int16_t handle, uint8_t *context, int32_t bound)
{
    int32_t result = 0;

    w1_iffw_put_word(context, 0u);
    w1_iffw_put_word(context + 2u, 0u);
    w1_iffw_put_word(context + W1_IFFW_FILE, (uint16_t)handle);
    w1_iffw_put_long(context + W1_IFFW_POSITION, 0u);
    w1_iffw_put_long(context + W1_IFFW_BOUND, (uint32_t)bound);
    w1_iffw_put_long(context + W1_IFFW_CHUNK_ID, 0u);
    w1_iffw_put_long(context + W1_IFFW_WRITTEN, 0u);
    w1_iffw_put_long(context + W1_IFFW_CHUNK_SIZE, 0u);
    if (W1C_CALL(w1c_iffw_lseek)(handle, 0, 0) < 0) {
        result = W1_IFFW_DOS_ERROR;
    } else if ((uint32_t)bound != W1_IFFW_UNKNOWN && ((uint32_t)bound & 1u) != 0u) {
        result = W1_IFFW_CLIENT_ERROR;
    }
    return result;
}

/* 2fac:4130 (216 bytes): open a group context inside the parent's open chunk (parent is its near address). The
   child copies the parent's client frame, handle, position and bound, and has no open chunk. When the parent's
   chunk size is known, the bound becomes the end of that chunk if that is nearer (or there was none). Refused
   (-6) when the parent has no open chunk, at an odd position, or with an odd bound. */
int32_t w1_demo_open_iff_subgroup(uint16_t parent, uint8_t *child)
{
    const uint8_t *from = (const uint8_t *)w1_near_pointer(parent);
    int32_t result = 0;

    w1_iffw_put_word(child, parent);
    w1_iffw_put_word(child + 2u, w1_iffw_word(from + 2u));
    w1_iffw_put_word(child + W1_IFFW_FILE, w1_iffw_word(from + W1_IFFW_FILE));
    w1_iffw_put_long(child + W1_IFFW_POSITION, w1_iffw_long(from + W1_IFFW_POSITION));
    w1_iffw_put_long(child + W1_IFFW_BOUND, w1_iffw_long(from + W1_IFFW_BOUND));
    w1_iffw_put_long(child + W1_IFFW_CHUNK_ID, 0u);
    w1_iffw_put_long(child + W1_IFFW_WRITTEN, 0u);
    w1_iffw_put_long(child + W1_IFFW_CHUNK_SIZE, 0u);
    if (w1_iffw_long(from + W1_IFFW_CHUNK_SIZE) != W1_IFFW_UNKNOWN) {
        uint32_t end = w1_iffw_long(from + W1_IFFW_CHUNK_SIZE) + w1_iffw_long(child + W1_IFFW_POSITION) -
                       w1_iffw_long(from + W1_IFFW_WRITTEN);
        uint32_t bound = w1_iffw_long(child + W1_IFFW_BOUND);
        if (bound == W1_IFFW_UNKNOWN || (int32_t)bound > (int32_t)end) {
            w1_iffw_put_long(child + W1_IFFW_BOUND, end);
        }
    }
    if (w1_iffw_long(from + W1_IFFW_CHUNK_ID) == 0u || (child[W1_IFFW_POSITION] & 1u) != 0u ||
        (w1_iffw_long(child + W1_IFFW_BOUND) != W1_IFFW_UNKNOWN && (child[W1_IFFW_BOUND] & 1u) != 0u)) {
        result = W1_IFFW_CLIENT_ERROR;
    }
    return result;
}

/* 2fac:40ca (101 bytes): start a group chunk (FORM, LIST, CAT  or PROP) in the parent: its header (4314), the
   4-byte subtype (4428), then the child context inside it (4130). The first failure is the result. */
int32_t w1_demo_start_iff_group(uint8_t *parent, int32_t id, int32_t size, int32_t subtype, uint8_t *child)
{
    uint8_t type[4];
    int32_t result = W1C_CALL(w1c_iffw_put_chunk_header)(parent, id, size);

    w1_iffw_put_long(type, (uint32_t)subtype);
    if (result == 0) {
        result = W1C_CALL(w1c_iffw_write_bytes)(parent, type, 4);
    }
    if (result == 0) {
        result = W1C_CALL(w1c_iffw_open_subgroup)(parent, child);
    }
    return result;
}
