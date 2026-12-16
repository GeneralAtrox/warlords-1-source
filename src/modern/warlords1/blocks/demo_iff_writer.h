#ifndef WARLORDS1_DEMO_IFF_WRITER_H
#define WARLORDS1_DEMO_IFF_WRITER_H
#include <stdint.h>

#include "block_hooks.h"

/* Warlords I Demo 1.02: the IFF writer library in segment 2fac (2fac:2a8c-2fac:47fe), which saves a planar
   bitmap as an ILBM file (FORM ILBM with BMHD, CMAP and a ByteRun1-packed BODY). No Retail counterpart.

   Group context (30 bytes, the original's layout; every long is little-endian):
     +00 parent context (near pointer, 0 for the file's own context)   +02 client frame (unused here)
     +04 DOS file handle      +06 position in the file (long)       +0a bound (long, 80000001h = none)
     +0e open chunk's id (long, 0 = none)   +12 open chunk's size (long, 80000001h = not yet known)
     +16 group subtype (long)   +1a bytes written into the open chunk (long)
   Results are longs (DX:AX): 0, -3 (a DOS error) or -6 (a client error). */

#define W1_IFFW_PARENT 0x00u
#define W1_IFFW_FILE 0x04u
#define W1_IFFW_POSITION 0x06u
#define W1_IFFW_BOUND 0x0au
#define W1_IFFW_CHUNK_ID 0x0eu
#define W1_IFFW_CHUNK_SIZE 0x12u
#define W1_IFFW_WRITTEN 0x1au
#define W1_IFFW_UNKNOWN 0x80000001u
#define W1_IFFW_DOS_ERROR (-3)
#define W1_IFFW_CLIENT_ERROR (-6)

static inline uint16_t w1_iffw_word(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static inline void w1_iffw_put_word(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static inline uint32_t w1_iffw_long(const uint8_t *p)
{
    return (uint32_t)w1_iffw_word(p) | ((uint32_t)w1_iffw_word(p + 2) << 16);
}

static inline void w1_iffw_put_long(uint8_t *p, uint32_t value)
{
    w1_iffw_put_word(p, (uint16_t)value);
    w1_iffw_put_word(p + 2, (uint16_t)(value >> 16));
}

/* Run-time library callees (Microsoft C): 2fac:6cfa write, 2fac:69fe lseek, 2fac:76f8 movedata. 2fac:2cc6 reverses
   the four bytes of a long in place (the IFF reader's byte-order helper, rebuilt by that lane). */
W1C_CALLEE(void, w1c_iffw_swap_long, (uint8_t *value));
W1C_CALLEE(int16_t, w1c_iffw_write, (int16_t handle, uint8_t *buffer, uint16_t count));
W1C_CALLEE(int32_t, w1c_iffw_lseek, (int16_t handle, int32_t offset, int16_t origin));

/* The writer's own routines, called through hooks so each is proven alone. */
W1C_CALLEE(int32_t, w1c_iffw_put_chunk_header, (uint8_t *context, int32_t id, int32_t size));
W1C_CALLEE(int32_t, w1c_iffw_write_bytes, (uint8_t *context, uint8_t *data, int32_t count));
W1C_CALLEE(int32_t, w1c_iffw_put_chunk_end, (uint8_t *context));

int32_t w1_demo_put_iff_chunk_header(uint8_t *context, int32_t id, int32_t size);
int32_t w1_demo_write_iff_bytes(uint8_t *context, uint8_t *data, int32_t count);
int32_t w1_demo_put_iff_chunk_end(uint8_t *context);
int32_t w1_demo_put_iff_chunk(uint8_t *context, int32_t id, int32_t size, uint8_t *data);
int32_t w1_demo_close_iff_group(uint8_t *context);
int32_t w1_demo_end_iff_group(uint8_t *context);
int32_t w1_demo_open_iff_writer(int16_t handle, uint8_t *context, int32_t bound);
int32_t w1_demo_open_iff_subgroup(uint16_t parent, uint8_t *child);
int32_t w1_demo_start_iff_group(uint8_t *parent, int32_t id, int32_t size, int32_t subtype, uint8_t *child);

uint16_t w1_demo_put_packed_dump(uint16_t dest, int16_t count, uint8_t *pack_state);
uint16_t w1_demo_put_packed_run(uint16_t dest, int16_t count, int16_t value, uint8_t *pack_state);
int32_t w1_demo_pack_row(uint8_t *source, uint8_t *dest, int32_t row_size, uint8_t *pack_state);

uint16_t w1_demo_swap_word_bytes(uint16_t value);
void w1_demo_swap_word_in_place(uint8_t *word);
int32_t w1_demo_init_ilbm_bitmap_header(uint8_t *header, const uint8_t *bitmap, uint8_t masking, uint8_t compression,
                                        uint16_t transparent, int16_t page_width, int16_t page_height);
int32_t w1_demo_put_ilbm_colour_map(uint8_t *context, const uint8_t *palette, uint8_t depth);
int32_t w1_demo_put_ilbm_body(uint8_t *context, const uint8_t *bitmap, uint16_t mask_segment, const uint8_t *header,
                              uint16_t buffer, int32_t buffer_size);
int16_t w1_demo_save_bitmap_as_ilbm(const uint8_t *bitmap, const uint8_t *path, const uint8_t *mask_segment,
                                    const uint8_t *palette);

#endif
