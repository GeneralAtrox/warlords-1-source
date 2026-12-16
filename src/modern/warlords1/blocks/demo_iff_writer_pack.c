#include <stdint.h>

#include "block_hooks.h"
#include "block_io.h"
#include "demo_iff_writer.h"

/* Demo 1.02 IFF writer: the ByteRun1 row packer. pack_state is DGROUP 97e6h: the packed byte count of the row
   (long, 97e6h) and the 256-byte literal buffer (97eah). Destinations are near addresses. */

#define W1_IFFW_LITERALS 4u

W1C_CALLEE_HOOK(uint16_t, w1c_iffw_put_dump, (uint16_t dest, int16_t count))
W1C_CALLEE_HOOK(uint16_t, w1c_iffw_put_run, (uint16_t dest, int16_t count, int16_t value))

static void w1_iffw_count_bytes(uint8_t *pack_state, uint32_t count)
{
    w1_iffw_put_long(pack_state, w1_iffw_long(pack_state) + count);
}

/* 2fac:45e0 (89 bytes): a literal run. Stores count - 1 (low byte) and then the first count bytes of the literal
   buffer at dest; the packed count grows by 1 + count (by 1 for a count of 0 or less). Returns the address after
   them. */
uint16_t w1_demo_put_packed_dump(uint16_t dest, int16_t count, uint8_t *pack_state)
{
    uint8_t *out = (uint8_t *)w1_near_pointer(dest);
    int16_t i;

    out[0] = (uint8_t)((uint8_t)count - 1u);
    w1_iffw_count_bytes(pack_state, 1u);
    if (count <= 0) {
        return (uint16_t)(dest + 1u);
    }
    w1_iffw_count_bytes(pack_state, (uint32_t)(int32_t)count);
    for (i = 0; i < count; i++) {
        out[1 + i] = pack_state[W1_IFFW_LITERALS + (uint16_t)i];
    }
    return (uint16_t)(dest + 1u + (uint16_t)count);
}

/* 2fac:463a (52 bytes): a repeat run: stores 1 - count (low byte) and the byte value at dest; the packed count
   grows by 2. Returns dest + 2. */
uint16_t w1_demo_put_packed_run(uint16_t dest, int16_t count, int16_t value, uint8_t *pack_state)
{
    uint8_t *out = (uint8_t *)w1_near_pointer(dest);

    out[0] = (uint8_t)(1u - (uint8_t)count);
    w1_iffw_count_bytes(pack_state, 1u);
    out[1] = (uint8_t)value;
    w1_iffw_count_bytes(pack_state, 1u);
    return (uint16_t)(dest + 2u);
}

static uint8_t w1_iffw_source_byte(uint16_t segment, uint16_t offset)
{
    return *(const uint8_t *)w1_dos_pointer(segment, offset);
}

/* 2fac:466e (395 bytes): pack one row of row_size bytes (at least 1) with ByteRun1. source is a far pointer variable
   (offset, segment) and dest a near pointer variable; both are left past the row. Literal runs are cut at 128
   bytes; three or more equal bytes become a repeat run (two at the start of a literal), cut at 128. Returns the
   packed byte count. */
int32_t w1_demo_pack_row(uint8_t *source, uint8_t *dest, int32_t row_size, uint8_t *pack_state)
{
    uint16_t offset = w1_iffw_word(source);
    uint16_t segment = w1_iffw_word(source + 2);
    uint16_t out = w1_iffw_word(dest);
    uint8_t *literals = pack_state + W1_IFFW_LITERALS;
    uint8_t last, value;
    int16_t mode = 0, start = 0, count = 1;

    w1_iffw_put_long(pack_state, 0u);
    value = w1_iffw_source_byte(segment, offset++);
    last = value;
    literals[0] = value;
    for (row_size--; row_size != 0; row_size--) {
        value = w1_iffw_source_byte(segment, offset++);
        literals[(uint16_t)count] = value;
        count++;
        if (mode == 0) {
            if (count > 0x80) {
                out = W1C_CALL(w1c_iffw_put_dump)(out, (int16_t)(count - 1));
                literals[0] = value;
                count = 1;
                start = 0;
            } else if (value == last) {
                if (count - start >= 3) {
                    if (start > 0) {
                        out = W1C_CALL(w1c_iffw_put_dump)(out, start);
                    }
                    mode = 1;
                } else if (start == 0) {
                    mode = 1;
                }
            } else {
                start = (int16_t)(count - 1);
            }
        } else if (mode == 1) {
            if (value != last || count - start > 0x80) {
                out = W1C_CALL(w1c_iffw_put_run)(out, (int16_t)(count - start - 1), (int16_t)(int8_t)last);
                literals[0] = value;
                count = 1;
                start = 0;
                mode = 0;
            }
        }
        last = value;
    }
    if (mode == 0) {
        out = W1C_CALL(w1c_iffw_put_dump)(out, count);
    } else if (mode == 1) {
        out = W1C_CALL(w1c_iffw_put_run)(out, (int16_t)(count - start), (int16_t)(int8_t)last);
    }
    w1_iffw_put_word(source, offset);
    w1_iffw_put_word(source + 2, segment);
    w1_iffw_put_word(dest, out);
    return (int32_t)w1_iffw_long(pack_state);
}
