#include <stdint.h>

#include "hooks_r10d.h"

/* Packed picture loading (segment 12ea), round 10 batch d. Block form from the disassembly. */

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

static void set_word(uint8_t *at, uint16_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
}

/* 12ea:000a load_packed_picture. The path is folder + name in an 80-byte local; 1304:000a opens it (mode 2)
   into ds:9e68, -1 returns 0. 1304:0070 reads the 6-byte header to ds:9e6a (width ds:9e6c, height ds:9e6e);
   3845:029e allocates the planar picture, 0 reports text b26h (39e5:09fa) and returns 0 with the file left
   open. Otherwise 3845:0838(picture, 0), a 2048-byte far buffer (39e5:25e0(800h, 1)) and the decoder
   12df:0039 fills the four plane segments (picture words 0ah..10h) from the file in 400h-byte halves,
   (width / 8) * height bytes a plane; the buffer is freed, the file closed, and 1 returned. */
int16_t w1_load_packed_picture_r10d(uint8_t *picture, const uint8_t *folder, const uint8_t *name,
                                    uint8_t *handle, uint8_t *header)
{
    uint8_t path[80];
    uint16_t at = 0;
    uint16_t i;
    uint32_t buffer;
    uint16_t half;
    int16_t width;
    int16_t height;
    int16_t plane;

    for (i = 0; folder[i] != 0; ++i) {
        path[at++] = folder[i];
    }
    for (i = 0; name[i] != 0; ++i) {
        path[at++] = name[i];
    }
    path[at] = 0;
    set_word(handle, W1C_CALL(w1c_dos_open_r10d)(path, 2));
    if (word_at(handle) == 0xffff) {
        return 0;
    }
    W1C_CALL(w1c_dos_read_r10d)(word_at(handle), header, 6);
    if (W1C_CALL(w1c_allocate_picture_r10d)(picture, (int16_t)word_at(header + 2), word_at(header + 4)) == 0) {
        W1C_CALL(w1c_report_error_r10d)(0xb26);
        return 0;
    }
    W1C_CALL(w1c_prepare_picture_r10d)(picture, 0);
    buffer = W1C_CALL(w1c_farcalloc_r10d)(0x800, 1);
    half = (uint16_t)((uint16_t)buffer + 0x400);
    width = (int16_t)word_at(header + 2);
    height = (int16_t)word_at(header + 4);
    plane = (int16_t)((int16_t)(width / 8) * height);
    W1C_CALL(w1c_decode_planes_r10d)(0, word_at(picture + 0xa), word_at(handle), (uint16_t)buffer,
                                     (uint16_t)(buffer >> 16), half, (uint16_t)(buffer >> 16), 0x400,
                                     (uint16_t)plane, 4, 0, word_at(picture + 0xc), 0, word_at(picture + 0xe), 0,
                                     word_at(picture + 0x10), 0);
    W1C_CALL(w1c_farfree_r10d)(buffer);
    W1C_CALL(w1c_dos_close_r10d)(word_at(handle));
    return 1;
}
