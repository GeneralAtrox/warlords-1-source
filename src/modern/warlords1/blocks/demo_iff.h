#ifndef WARLORDS1_DEMO_IFF_H
#define WARLORDS1_DEMO_IFF_H
#include <stdint.h>

#include "block_hooks.h"

/* Warlords I Demo 1.02 reads its pictures as IFF ILBM files (MAIN.LBM, CURS.LBM, ...) with the reader in
   segment 2fac (2fac:289e-3c58); Retail 2.10 uses packed .PCK pictures instead. The reader keeps one stream
   context per group level, 1Eh bytes, on the caller's stack. Near pointers are DGROUP offsets; a far pointer
   variable is an offset word then a segment word (segment 0 stands for DGROUP in this C). */
enum {
    W1_IFF_PARENT = 0x00,   /* near pointer to the enclosing context, 0 at the file level */
    W1_IFF_CLIENT = 0x02,   /* near pointer to the client: far callbacks LIST +0, PROP +4, FORM +8, CAT +0Ch */
    W1_IFF_FILE = 0x04,     /* DOS handle */
    W1_IFF_POSITION = 0x06, /* long: bytes consumed in this group */
    W1_IFF_BOUND = 0x0a,    /* long: bytes this group may hold */
    W1_IFF_ID = 0x0e,       /* long: current chunk identifier, or a negative status */
    W1_IFF_SIZE = 0x12,     /* long: current chunk size (byte-swapped from the file) */
    W1_IFF_TYPE = 0x16,     /* long: group type (ILBM, ...) */
    W1_IFF_DONE = 0x1a,     /* long: bytes read from the current chunk */
    W1_IFF_CONTEXT_BYTES = 0x1e
};

/* Chunk identifiers as the little-endian long the original compares. */
#define W1_IFF_FORM ((int32_t)0x4d524f46L)
#define W1_IFF_LIST ((int32_t)0x5453494cL)
#define W1_IFF_CAT ((int32_t)0x20544143L)
#define W1_IFF_PROP ((int32_t)0x504f5250L)

static inline uint16_t w1_iff_word(const uint8_t *bytes, int at)
{
    return (uint16_t)(bytes[at] | ((uint16_t)bytes[at + 1] << 8));
}

static inline void w1_iff_put_word(uint8_t *bytes, int at, uint16_t value)
{
    bytes[at] = (uint8_t)value;
    bytes[at + 1] = (uint8_t)(value >> 8);
}

static inline int32_t w1_iff_long(const uint8_t *bytes, int at)
{
    return (int32_t)((uint32_t)w1_iff_word(bytes, at) | ((uint32_t)w1_iff_word(bytes, at + 2) << 16));
}

static inline void w1_iff_put_long(uint8_t *bytes, int at, int32_t value)
{
    w1_iff_put_word(bytes, at, (uint16_t)((uint32_t)value & 0xffffu));
    w1_iff_put_word(bytes, at + 2, (uint16_t)((uint32_t)value >> 16));
}

/* Original callees shared between the demo_iff_*.c files (their hooks are defined once in the library). */
W1C_CALLEE(int32_t, w1c_demo_iff_read_bytes, (uint8_t *context, uint8_t *buffer, int32_t count));
W1C_CALLEE(int16_t, w1c_demo_iff_repack, (uint8_t *picture, uint16_t width, uint16_t rows, uint16_t planes));

int16_t w1_demo_unpack_byterun_row(uint8_t *source, uint8_t *target, int16_t source_left, int16_t target_left);

#endif
