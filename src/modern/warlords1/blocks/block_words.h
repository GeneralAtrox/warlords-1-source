#ifndef WARLORDS1_BLOCK_WORDS_H
#define WARLORDS1_BLOCK_WORDS_H
#include <stdint.h>

/* Little-endian words at a DGROUP address inside a block whose first byte is the original's offset `anchor`. */
static inline uint16_t w1b_word(const uint8_t *block, uint16_t anchor, uint16_t address)
{
    const uint8_t *p = block + ((int32_t)address - (int32_t)anchor);
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static inline void w1b_put(uint8_t *block, uint16_t anchor, uint16_t address, uint16_t value)
{
    uint8_t *p = block + ((int32_t)address - (int32_t)anchor);
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

#endif
