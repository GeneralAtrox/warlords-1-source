#include <stdint.h>

#include "block_words.h"

/* 105f:0090. Draws an eight-row, one-byte-wide glyph through a 256-entry word lookup into the picture's
   destination segment. The glyph comes from the ROM font (F000:FA6E) or the DGROUP font at 013c; each row byte
   is optionally inverted. The signed selector byte at DGROUP 0214+selector_index picks the lookup bank at
   95fc + selector*0200. Row offsets are the words at b392 + row_group*16 + 2*row; the destination offset is the
   picture's word at +16h (DGROUP 6016) plus x*2. */
void w1_draw_bitmap_glyph_via_lookup(int16_t x, int16_t row_group, int16_t glyph, int16_t selector_index,
                                     int16_t invert, int16_t data_font, const uint8_t *dgroup_font,
                                     const uint8_t *rom_font, const uint8_t *lookup, const uint8_t *row_offsets,
                                     const uint8_t *picture_base, uint8_t *destination)
{
    uint8_t selector = dgroup_font[(uint16_t)(0x0214u + (uint16_t)selector_index) - 0x013cu];
    int32_t signed_selector = selector < 0x80u ? (int32_t)selector : (int32_t)selector - 256;
    uint16_t lookup_base = (uint16_t)(0x95fcL + signed_selector * 0x0200L);
    const uint8_t *font = data_font == 0 ? rom_font : dgroup_font;
    uint16_t font_base = data_font == 0 ? 0xfa6eu : 0x013cu;
    uint16_t glyph_base = (uint16_t)(font_base + (uint32_t)(uint16_t)glyph * 8u);
    uint16_t write_base = (uint16_t)(w1b_word(picture_base, 0x6016u, 0x6016u) + (uint32_t)(uint16_t)x * 2u);
    uint16_t group_base = (uint16_t)(0xb392u + (uint32_t)(uint16_t)row_group * 16u);
    uint8_t xor_mask = invert == 0 ? 0 : 0xffu;

    for (uint16_t row = 0; row < 8; ++row) {
        uint8_t bits = (uint8_t)(font[(uint16_t)(glyph_base + row) - font_base] ^ xor_mask);
        uint16_t row_base = w1b_word(row_offsets, 0xb392u, (uint16_t)(group_base + 2u * row));
        uint16_t value = w1b_word(lookup, 0x93fcu, (uint16_t)(lookup_base + 2u * bits));
        w1b_put(destination, 0, (uint16_t)(row_base + write_base), value);
    }
}
