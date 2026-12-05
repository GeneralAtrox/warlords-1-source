#include <stdint.h>

#include "block_hooks.h"
#include "block_words.h"

/* Sound sequence slots and the bitmap font. */

int16_t w1_has_occupied_sound_sequence_slot(const uint8_t *slots)
{
    for (uint16_t slot = 0; slot < 4u; ++slot) {
        if (slots[slot * 0x28u + 2u] != 0u) {
            return 1;
        }
    }
    return 0;
}

#define W1_GLYPH_READ_WORD(p) ((uint16_t)((uint16_t)(p)[0] | ((uint16_t)(p)[1] << 8)))

int16_t w1_get_bitmap_glyph_index(int16_t code, const uint8_t *class_table, const uint8_t *font_state)
{
    const uint16_t context = W1_GLYPH_READ_WORD(font_state);
    const uint16_t link_address = (uint16_t)(context + 0x3eu);
    const uint8_t *font_link = font_state + ((int32_t)link_address - 0xae2eL);
    const uint16_t font = W1_GLYPH_READ_WORD(font_link);
    const uint16_t flags_address = (uint16_t)(font + 0x14u);
    uint16_t index = (uint16_t)code;

    if ((font_state[(int32_t)flags_address - 0xae2eL] & 2u) != 0) {
        const uint16_t class_address = (uint16_t)(index + 0x8e07u);
        const uint8_t *class_byte = class_table + ((int32_t)class_address - 0x8e07L);

        if ((*class_byte & 2u) != 0 && (*class_byte & 2u) != 0) {
            index = (uint16_t)(index - 0x20u);
        }
    }

    const uint16_t first_address = (uint16_t)(font + 0x0au);
    const uint8_t *first_code = font_state + ((int32_t)first_address - 0xae2eL);
    index = (uint16_t)(index - W1_GLYPH_READ_WORD(first_code));
    if (index >= 0x8000u) {
        index = 0;
    }

    const uint16_t max_address = (uint16_t)(font + 0x0cu);
    const uint8_t *max_index = font_state + ((int32_t)max_address - 0xae2eL);
    const uint16_t maximum = W1_GLYPH_READ_WORD(max_index);
    if (maximum >= 0x8000u || index > maximum) {
        index = 0;
    }
    return (int16_t)index;
}

#undef W1_GLYPH_READ_WORD
