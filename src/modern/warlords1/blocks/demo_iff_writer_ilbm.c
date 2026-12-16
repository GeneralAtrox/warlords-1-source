#include <stdint.h>

#include "block_hooks.h"
#include "block_io.h"
#include "demo_iff_writer.h"

/* Demo 1.02 IFF writer: the ILBM chunks. A planar bitmap (near) has its row count at +06, its row length in words
   at +08, one plane segment per plane from +0a (each plane starts at offset 0) and its plane count at +18 (byte).
   The bitmap header (BMHD, 20 bytes): width, height, x, y, planes, masking, compression, pad, transparent colour,
   x and y aspect, page width and page height. */

uint16_t w1_select_ega_read_write_plane(int16_t plane);

W1C_CALLEE_HOOK(uint16_t, w1c_iffw_swap_word_bytes, (uint16_t value))
W1C_CALLEE_HOOK(int32_t, w1c_iffw_write_rgb, (uint8_t *context, uint8_t *data, int32_t count))
W1C_CALLEE_HOOK(void, w1c_iffw_movedata, (uint16_t source_segment, uint16_t source_offset, uint16_t dest_segment,
                                          uint16_t dest_offset, uint16_t count))
W1C_CALLEE_HOOK(int32_t, w1c_iffw_pack_row, (uint8_t *source, uint8_t *dest, int32_t row_size))

/* 2fac:39c2 (12 bytes): the word with its two bytes exchanged (Intel to IFF byte order). */
uint16_t w1_demo_swap_word_bytes(uint16_t value)
{
    return (uint16_t)((uint16_t)(value >> 8) | (uint16_t)(value << 8));
}

/* 2fac:2cae (23 bytes): exchange the two bytes of the word at a near address, through 39c2. */
void w1_demo_swap_word_in_place(uint8_t *word)
{
    w1_iffw_put_word(word, W1C_CALL(w1c_iffw_swap_word_bytes)(w1_iffw_word(word)));
}

/* 2fac:3c5a (151 bytes): fill a bitmap header for the bitmap: width 16 pixels per row word, the bitmap's height,
   x = y = 0, 4 planes, the masking, compression and transparent colour given, aspect 1:1 and the page size.
   A 320x200 page gets aspect 10:11, 320 by any other height 20:11, 640x200 5:11 and 640 by another height 10:11.
   The odd-width refusal after the aspect is unreachable (the width is a multiple of 16). Returns 0. */
int32_t w1_demo_init_ilbm_bitmap_header(uint8_t *header, const uint8_t *bitmap, uint8_t masking, uint8_t compression,
                                        uint16_t transparent, int16_t page_width, int16_t page_height)
{
    uint16_t words = (uint16_t)(w1_iffw_word(bitmap + 8u) << 1);
    uint8_t aspect = 0u;

    w1_iffw_put_word(header, (uint16_t)(words << 3));
    w1_iffw_put_word(header + 2u, w1_iffw_word(bitmap + 6u));
    w1_iffw_put_word(header + 6u, 0u);
    w1_iffw_put_word(header + 4u, 0u);
    header[8] = 4u;
    header[9] = masking;
    header[10] = compression;
    header[11] = 0u;
    w1_iffw_put_word(header + 12u, transparent);
    header[15] = 1u;
    header[14] = 1u;
    w1_iffw_put_word(header + 16u, (uint16_t)page_width);
    w1_iffw_put_word(header + 18u, (uint16_t)page_height);
    if (page_width == 0x140) {
        aspect = page_height == 200 ? 10u : 0x14u;
    } else if (page_width == 0x280) {
        aspect = page_height == 200 ? 5u : 10u;
    }
    if (aspect != 0u) {
        header[14] = aspect;
        header[15] = 0x0bu;
    }
    if ((words & 1u) != 0u) {
        return W1_IFFW_CLIENT_ERROR;
    }
    return 0;
}

/* 2fac:3cf2 (213 bytes): the CMAP chunk: 2^depth colours (depth at most 6) from palette words 0RGB (4 bits each),
   written as three bytes R0, G0, B0 (each nibble shifted to the high half). The first failure is the result. */
int32_t w1_demo_put_ilbm_colour_map(uint8_t *context, const uint8_t *palette, uint8_t depth)
{
    uint32_t colours;
    int32_t result;

    if (depth > 6u) {
        depth = 6u;
    }
    colours = (uint32_t)(int32_t)(int16_t)(1u << depth);
    result = W1C_CALL(w1c_iffw_put_chunk_header)(context, 0x50414d43, (int32_t)(colours * 3u));
    if (result != 0) {
        return result;
    }
    for (; colours != 0u; colours--) {
        uint16_t colour = w1_iffw_word(palette);
        uint8_t rgb[3];
        rgb[0] = (uint8_t)((uint8_t)(colour >> 4) & 0xf0u);
        rgb[1] = (uint8_t)((uint8_t)colour & 0xf0u);
        rgb[2] = (uint8_t)((uint8_t)(colour << 4) & 0xf0u);
        result = W1C_CALL(w1c_iffw_write_rgb)(context, rgb, 3);
        if (result != 0) {
            return result;
        }
        palette += 2;
    }
    return W1C_CALL(w1c_iffw_put_chunk_end)(context);
}

/* 2fac:3dc8 (628 bytes): the BODY chunk (size filled in at its end). Refused (-6) when the buffer cannot hold a
   worst-case packed row, the compression is not 0 or 1, the bitmap's height is not the header's, the bitmap has
   fewer planes than the header or the header more than 6. Each row writes every plane in turn and then the mask
   (from segment mask_segment, when not 0): packed by 466e into the buffer, or for compression 0 copied by movedata
   and written raw. When the first two plane segments are the same (planes in video memory) each plane is selected
   with select_ega_read_write_plane first, and the raw copy then goes to segment 1 instead of DGROUP (the
   original passes that flag as movedata's destination segment). The first failure is the result. */
int32_t w1_demo_put_ilbm_body(uint8_t *context, const uint8_t *bitmap, uint16_t mask_segment, const uint8_t *header,
                              uint16_t buffer, int32_t buffer_size)
{
    int32_t row_bytes = (int32_t)(int16_t)(w1_iffw_word(bitmap + 8u) << 1);
    int16_t planes = header[8];
    uint16_t same = 0u;
    uint8_t place[7 * 4];
    int16_t total, rows, plane;
    int32_t result;

    if (((row_bytes + 0x7f) >> 7) + row_bytes > buffer_size || header[10] > 1u ||
        w1_iffw_word(bitmap + 6u) != w1_iffw_word(header + 2u) || bitmap[0x18] < (uint16_t)planes || planes > 6) {
        return W1_IFFW_CLIENT_ERROR;
    }
    total = (int16_t)(planes + (mask_segment != 0u ? 1 : 0));
    if (w1_iffw_word(bitmap + 0x0au) == w1_iffw_word(bitmap + 0x0cu)) {
        same = 1u;
    }
    for (plane = 0; plane < planes; plane++) {
        w1_iffw_put_word(place + 4 * plane, 0u);
        w1_iffw_put_word(place + 4 * plane + 2, w1_iffw_word(bitmap + 0x0au + 2u * (uint16_t)plane));
    }
    if (mask_segment != 0u) {
        w1_iffw_put_word(place + 4 * planes, 0u);
        w1_iffw_put_word(place + 4 * planes + 2, mask_segment);
    }
    result = W1C_CALL(w1c_iffw_put_chunk_header)(context, 0x59444f42, (int32_t)W1_IFFW_UNKNOWN);
    if (result != 0) {
        return result;
    }
    for (rows = (int16_t)w1_iffw_word(header + 2u); rows > 0; rows--) {
        for (plane = 0; plane < total; plane++) {
            uint8_t *at = place + 4 * plane;
            if (same != 0u) {
                w1_select_ega_read_write_plane(plane);
            }
            if (header[10] == 0u) {
                W1C_CALL(w1c_iffw_movedata)(w1_iffw_word(at + 2), w1_iffw_word(at), same, buffer, (uint16_t)row_bytes);
                result = W1C_CALL(w1c_iffw_write_bytes)(context, (uint8_t *)w1_near_pointer(buffer), row_bytes);
                w1_iffw_put_word(at, (uint16_t)(w1_iffw_word(at) + (uint16_t)row_bytes));
            } else {
                uint8_t out[2];
                int32_t packed;
                w1_iffw_put_word(out, buffer);
                packed = W1C_CALL(w1c_iffw_pack_row)(at, out, row_bytes);
                result = W1C_CALL(w1c_iffw_write_bytes)(context, (uint8_t *)w1_near_pointer(buffer), packed);
            }
            if (result != 0) {
                return result;
            }
        }
    }
    return W1C_CALL(w1c_iffw_put_chunk_end)(context);
}
