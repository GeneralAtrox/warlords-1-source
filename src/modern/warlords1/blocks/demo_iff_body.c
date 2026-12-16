#include <stdint.h>

#include "block_hooks.h"
#include "block_io.h"
#include "demo_iff.h"

/* Demo 1.02 ILBM BODY decoding (segment 2fac): rows of each plane, plain or ByteRun1-packed, from a DGROUP
   read buffer refilled from the file into the picture's plane segments. Memory is reached a byte at a time
   through w1_dos_pointer (segment 0 is DGROUP) so 16-bit offsets wrap as in the original. */

W1C_CALLEE_HOOK(void, w1c_demo_select_read_write_plane, (int16_t plane))

static uint8_t far_get(uint16_t segment, uint16_t offset)
{
    return *(const uint8_t *)w1_dos_pointer(segment, offset);
}

static void far_put(uint16_t segment, uint16_t offset, uint8_t value)
{
    *(uint8_t *)w1_dos_pointer(segment, offset) = value;
}

/* movedata: `count` bytes forward, byte by byte (REP MOVSB). */
static void far_copy(uint16_t from_segment, uint16_t from, uint16_t to_segment, uint16_t to, uint16_t count)
{
    while (count-- != 0) {
        far_put(to_segment, to++, far_get(from_segment, from++));
    }
}

/* 2fac:38ce (209 bytes): one ByteRun1 row: `source` and `target` are near pointers to far pointer variables
   (offset, segment), advanced past what was used. A control byte n >= 0 copies n+1 bytes, -1..-127 repeats the
   next byte 1-n times, -128 is skipped. Returns 0 when `target_left` bytes were made, 1 when the source ran out
   (`source_left`) or a run would overflow the row; the counts are tested by their sign as 16-bit words. */
int16_t w1_demo_unpack_byterun_row(uint8_t *source, uint8_t *target, int16_t source_left, int16_t target_left)
{
    uint16_t from = w1_iff_word(source, 0), from_segment = w1_iff_word(source, 2);
    uint16_t to = w1_iff_word(target, 0), to_segment = w1_iff_word(target, 2);
    uint16_t left = (uint16_t)source_left, need = (uint16_t)target_left;
    int16_t failed = 1;

    for (;;) {
        int16_t n;

        if ((int16_t)need <= 0) {
            failed = 0;
            break;
        }
        left = (uint16_t)(left - 1u);
        if ((int16_t)left < 0) {
            break;
        }
        n = (int8_t)far_get(from_segment, from++);
        if (n >= 0) {
            n = (int16_t)(n + 1);
            left = (uint16_t)(left - (uint16_t)n);
            need = (uint16_t)(need - (uint16_t)n);
            if ((int16_t)left < 0 || (int16_t)need < 0) {
                break;
            }
            far_copy(from_segment, from, to_segment, to, (uint16_t)n);
            from = (uint16_t)(from + (uint16_t)n);
            to = (uint16_t)(to + (uint16_t)n);
        } else if (n != -128) {
            uint8_t value;

            n = (int16_t)(1 - n);
            left = (uint16_t)(left - 1u);
            if ((int16_t)left < 0) {
                break;
            }
            need = (uint16_t)(need - (uint16_t)n);
            if ((int16_t)need < 0) {
                break;
            }
            value = far_get(from_segment, from++);
            while (n-- > 0) {
                far_put(to_segment, to++, value);
            }
        }
    }
    w1_iff_put_word(source, 0, from);
    w1_iff_put_word(source, 2, from_segment);
    w1_iff_put_word(target, 0, to);
    w1_iff_put_word(target, 2, to_segment);
    return failed;
}

/* The original's frame: 17 far pointers (one per plane, mask last), then the compression byte and the row
   counter, which a mask after 17 planes overwrites as an 18th pointer. */
enum { TABLE_WORDS = 2 * 18, COMPRESSION = 2 * 17, ROW = 2 * 17 + 1 };

/* 2fac:354e (892 bytes): the BODY of `context` into `picture` (+6 rows, +8 words a row, +0Ah plane
   segments) by the BMHD `header` (+0 width, +2 height, +8 planes, +9 masking, +0Ah compression), with the mask
   plane in `mask_segment` (0: skipped) and `buffer`/`buffer_bytes` a DGROUP read buffer whose first row is the
   scratch row for skipped planes. -6 for a header the picture cannot take, -7 for a short or bad row, a read
   status as it came; 0 after every row. Ends by repacking the planes when the screen (`screen`, ds:[7ddc])
   wants another plane count. */
int32_t w1_demo_decode_lbm_body(uint8_t *context, uint8_t *picture, uint16_t mask_segment, const uint8_t *header,
                                uint16_t buffer, int32_t buffer_bytes, const uint8_t *screen)
{
    uint16_t table[TABLE_WORDS];
    uint8_t planes = header[8], count;
    uint16_t row_bytes = (uint16_t)(((uint16_t)(w1_iff_word(header, 0) + 15u) >> 4) << 1);
    uint16_t need = (uint16_t)(row_bytes + ((uint16_t)(row_bytes + 0x7fu) >> 7));
    int16_t rows = (int16_t)w1_iff_word(header, 2), contiguous = 0;
    uint16_t source, start, read_at, k;
    uint32_t capacity = (uint32_t)buffer_bytes;

    table[COMPRESSION] = header[0xa];
    if ((uint8_t)table[COMPRESSION] > 1) {
        return -6;
    }
    if (w1_iff_word(picture, 0xa) == w1_iff_word(picture, 0xc)) {
        contiguous = 1;
    }
    if ((uint16_t)(w1_iff_word(picture, 8) << 1) != row_bytes || ((uint32_t)need << 1) > capacity || planes > 0x11) {
        return -6;
    }
    if ((int16_t)w1_iff_word(picture, 6) < rows) {
        rows = (int16_t)w1_iff_word(picture, 6);
    }
    for (k = 0; k < planes; k++) {
        table[2 * k] = 0;
        table[2 * k + 1] = w1_iff_word(picture, 0xa + 2 * k);
    }
    for (; k < 17; k++) {
        table[2 * k] = 0;
        table[2 * k + 1] = 0;
    }
    if (header[9] == 1) {
        table[2 * planes] = 0;
        table[2 * planes + 1] = mask_segment;
        planes++;
    }
    source = buffer;
    buffer = (uint16_t)(buffer + row_bytes);
    capacity -= row_bytes;
    read_at = (uint16_t)(capacity + buffer);
    start = buffer;
    count = planes;
    for (table[ROW] = 0; (int16_t)table[ROW] < rows; table[ROW]++) {
        for (k = 0; k < count; k++) {
            uint8_t scratch[4], pointer[4];
            uint16_t used = (uint16_t)(read_at - start), left = (uint16_t)((uint16_t)capacity - used);
            int in_table;

            if (contiguous) {
                W1C_CALL(w1c_demo_select_read_write_plane)((int16_t)k);
            }
            in_table = table[2 * k] != 0 || table[2 * k + 1] != 0;
            w1_iff_put_word(scratch, 0, (uint16_t)(in_table ? table[2 * k] : source));
            w1_iff_put_word(scratch, 2, table[2 * k + 1]);
            if (need > left) {
                int32_t avail = (int32_t)((uint32_t)w1_iff_long(context, W1_IFF_SIZE) -
                                          (uint32_t)w1_iff_long(context, W1_IFF_DONE));
                int32_t status;

                far_copy(0, read_at, 0, start, left);
                if ((uint32_t)avail < used) {
                    used = (uint16_t)(w1_iff_word(context, W1_IFF_SIZE) - w1_iff_word(context, W1_IFF_DONE));
                    capacity = (uint16_t)(left + used);
                }
                status = W1C_CALL(w1c_demo_iff_read_bytes)(context,
                                                          (uint8_t *)w1_near_pointer((uint16_t)(start + left)),
                                                          (int32_t)used);
                if (status != 0) {
                    return status;
                }
                read_at = start;
                left = (uint16_t)capacity;
            }
            if ((uint8_t)table[COMPRESSION] == 0) {
                if (row_bytes > left) {
                    return -7;
                }
                far_copy(0, read_at, w1_iff_word(scratch, 2), w1_iff_word(scratch, 0), row_bytes);
                read_at = (uint16_t)(read_at + row_bytes);
                w1_iff_put_word(scratch, 0, (uint16_t)(w1_iff_word(scratch, 0) + row_bytes));
            } else {
                w1_iff_put_word(pointer, 0, read_at);
                w1_iff_put_word(pointer, 2, 0);
                if (w1_demo_unpack_byterun_row(pointer, scratch, (int16_t)left, (int16_t)row_bytes) != 0) {
                    return -7;
                }
                read_at = w1_iff_word(pointer, 0);
            }
            if (in_table) {
                table[2 * k] = w1_iff_word(scratch, 0);
            }
        }
    }
    if (header[8] != w1_iff_word(screen, 0xe)) {
        W1C_CALL(w1c_demo_iff_repack)(picture, (uint16_t)(((uint16_t)(w1_iff_word(header, 0) + 15u) >> 4) << 1),
                                      w1_iff_word(picture, 6), w1_iff_word(screen, 0x10));
    }
    return 0;
}
