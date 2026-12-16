#include <stdint.h>

#include "block_hooks.h"
#include "demo_iff_writer.h"

/* Demo 1.02 IFF writer: save a planar bitmap as an ILBM file (2fac:2a8c, no direct caller in the Demo).

   The two group contexts live in the original's stack frame and the FORM context keeps the file context's near
   address as its parent, so they are passed on as the plain DGROUP words the original's frame gives them when
   it is entered with its two arguments (BP = DFE6h under tools/check_function.py): the file context at BP-22h,
   the FORM context at BP-40h. */

#define W1_IFFW_FILE_CONTEXT 0xdfc4u
#define W1_IFFW_FORM_CONTEXT 0xdfa6u

W1C_CALLEE_HOOK(int16_t, w1c_iffw_open, (const uint8_t *path, uint16_t flags, uint16_t mode))
W1C_CALLEE_HOOK(int16_t, w1c_iffw_close, (int16_t handle))
W1C_CALLEE_HOOK(int32_t, w1c_iffw_init_header_save, (uint8_t *header, const uint8_t *bitmap, uint16_t masking,
                                                     uint16_t compression, uint16_t transparent, int16_t page_width,
                                                     int16_t page_height))
W1C_CALLEE_HOOK(int32_t, w1c_iffw_open_writer_word, (int16_t handle, uint16_t context, int32_t bound))
W1C_CALLEE_HOOK(int32_t, w1c_iffw_start_group_word, (uint16_t parent, int32_t id, int32_t size, int32_t subtype,
                                                     uint16_t child))
W1C_CALLEE_HOOK(void, w1c_iffw_swap_word_in_place, (uint8_t *word))
W1C_CALLEE_HOOK(int32_t, w1c_iffw_put_chunk_word, (uint16_t context, int32_t id, int32_t size, const uint8_t *data))
W1C_CALLEE_HOOK(int32_t, w1c_iffw_put_colour_map_word, (uint16_t context, const uint8_t *palette, uint16_t depth))
W1C_CALLEE_HOOK(int32_t, w1c_iffw_put_body_word, (uint16_t context, const uint8_t *bitmap, uint16_t mask_segment,
                                                  const uint8_t *header, uint8_t *buffer, int32_t buffer_size))
W1C_CALLEE_HOOK(int32_t, w1c_iffw_end_group_word, (uint16_t context))
W1C_CALLEE_HOOK(int32_t, w1c_iffw_close_group_word, (uint16_t context))

/* The header words that go out big-endian: width, height, x, y, transparent colour, page width and height. */
static void w1_iffw_swap_header(uint8_t *header)
{
    static const uint8_t words[7] = {0u, 2u, 4u, 6u, 12u, 16u, 18u};
    int i;

    for (i = 0; i < 7; i++) {
        W1C_CALL(w1c_iffw_swap_word_in_place)(header + words[i]);
    }
}

/* 2fac:2a8c (545 bytes): create the file (open with 8102h, 180h; -1 when that fails), then write FORM ILBM: a
   BMHD (3c5a with masking 1 when the mask segment at DGROUP a8d4h is set, compression 1, page 640x200; then the
   bitmap's plane count and x = y = 0), the CMAP from the palette at DGROUP 7e02h and the packed BODY through a
   512-byte buffer. Closes the file and returns 0; any failure returns -9 (fff7h) with the file left open. */
int16_t w1_demo_save_bitmap_as_ilbm(const uint8_t *bitmap, const uint8_t *path, const uint8_t *mask_segment,
                                    const uint8_t *palette)
{
    uint8_t header[20];
    uint8_t buffer[0x200];
    uint16_t mask = w1_iffw_word(mask_segment);
    int16_t handle = W1C_CALL(w1c_iffw_open)(path, 0x8102u, 0x180u);

    if (handle == -1) {
        return -1;
    }
    if ((uint16_t)W1C_CALL(w1c_iffw_init_header_save)(header, bitmap, mask != 0u ? 1u : 0u, 1u, 0u, 0x280, 200) !=
        0u) {
        return -9;
    }
    header[8] = bitmap[0x18];
    header[4] = header[5] = header[6] = header[7] = 0u;
    if (W1C_CALL(w1c_iffw_open_writer_word)(handle, W1_IFFW_FILE_CONTEXT, (int32_t)W1_IFFW_UNKNOWN) != 0 ||
        W1C_CALL(w1c_iffw_start_group_word)(W1_IFFW_FILE_CONTEXT, 0x4d524f46, (int32_t)W1_IFFW_UNKNOWN, 0x4d424c49,
                                            W1_IFFW_FORM_CONTEXT) != 0) {
        return -9;
    }
    w1_iffw_swap_header(header);
    if (W1C_CALL(w1c_iffw_put_chunk_word)(W1_IFFW_FORM_CONTEXT, 0x44484d42, 0x14, header) != 0) {
        return -9;
    }
    w1_iffw_swap_header(header);
    if (W1C_CALL(w1c_iffw_put_colour_map_word)(W1_IFFW_FORM_CONTEXT, palette, bitmap[0x18]) != 0 ||
        W1C_CALL(w1c_iffw_put_body_word)(W1_IFFW_FORM_CONTEXT, bitmap, w1_iffw_word(mask_segment), header, buffer,
                                         0x200) != 0 ||
        W1C_CALL(w1c_iffw_end_group_word)(W1_IFFW_FORM_CONTEXT) != 0 ||
        W1C_CALL(w1c_iffw_close_group_word)(W1_IFFW_FILE_CONTEXT) != 0) {
        return -9;
    }
    W1C_CALL(w1c_iffw_close)(handle);
    return 0;
}
