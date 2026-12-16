#include <stdint.h>
#include <string.h>

#include "block_hooks.h"
#include "block_words.h"

/* Demo 1.02 character-cell glyph routines (the packed display path and the setup screen frames). */

/* Retail 105f:0090 (blocks/seg_105f.c). Its block offsets are relative to each block's first byte, so the Demo
   layout (font 0134h with the selector bytes at 020ch, banks from 8ac2h, rows at a5b4h, picture pointer 7ddch)
   is the same call. */
void w1_draw_bitmap_glyph_via_lookup(int16_t x, int16_t row_group, int16_t glyph, int16_t selector_index,
                                     int16_t invert, int16_t data_font, const uint8_t *dgroup_font,
                                     const uint8_t *rom_font, const uint8_t *lookup, const uint8_t *row_offsets,
                                     const uint8_t *picture_base, uint8_t *destination);

/* Demo 1000:05aa (138 bytes). Clears the 2048 bytes at DGROUP 8ac2h, then fills four banks of 256 words: for
   colour c and mask m, bit b of m set puts c into bits 2b..2b+1 of the word. Every word is then byte-swapped, so
   a mask expands to eight two-bit pixels in display order. `table` is DGROUP 8ac2h. */
void w1_demo_build_packed_font_expansion_table(uint8_t *table)
{
    uint16_t at = 0;
    uint16_t color, mask, bit, i;

    memset(table, 0, 0x800);
    for (color = 0; color < 4; ++color) {
        for (mask = 0; mask < 0x100; ++mask) {
            uint16_t word = w1b_word(table, 0, at);

            for (bit = 0; bit < 8; ++bit) {
                uint16_t ink = ((mask >> bit) & 1u) ? color : 0;

                word = (uint16_t)(word | (uint16_t)(ink << (bit * 2u)));
            }
            w1b_put(table, 0, at, word);
            at = (uint16_t)(at + 2u);
        }
    }
    for (i = 0; i < 0x400; ++i) {
        uint16_t word = w1b_word(table, 0, (uint16_t)(2u * i));

        w1b_put(table, 0, (uint16_t)(2u * i), (uint16_t)((uint16_t)(word << 8) | (word >> 8)));
    }
}

/* Demo 1000:0636 (599 bytes). The instructions of retail 105f:0090 with the Demo's DGROUP operands: an eight-row
   glyph from the ROM font (F000:FA6E) or the DGROUP font at 0134h, optionally inverted, expanded through the
   bank the signed selector byte at 020ch+selector_index picks (8ac2h + selector*200h) into the picture the
   word at 7ddch names (+16h offset, +18h segment) at x*2 plus the row words at a5b4h + row_group*16. */
void w1_demo_draw_bitmap_glyph_via_lookup(int16_t x, int16_t row_group, int16_t glyph, int16_t selector_index,
                                          int16_t invert, int16_t data_font, const uint8_t *dgroup_font,
                                          const uint8_t *rom_font, const uint8_t *lookup,
                                          const uint8_t *row_offsets, const uint8_t *picture_base,
                                          uint8_t *destination)
{
    w1_draw_bitmap_glyph_via_lookup(x, row_group, glyph, selector_index, invert, data_font, dgroup_font, rom_font,
                                    lookup, row_offsets, picture_base, destination);
}

/* The character-cell glyph drawer the far pointer at DGROUP a0b8h holds (Demo 1000:0890 after start-up):
   (column, row, glyph, selector, invert, data_font). */
W1C_CALLEE_HOOK(void, w1c_demo_cell_glyph, (uint16_t column, uint16_t row, uint16_t glyph, uint16_t selector,
                                            uint16_t invert, uint16_t data_font))

/* Demo 1000:5cea (316 bytes). Frames the character cells (left, top)..(right, bottom) with DGROUP-font glyphs
   0-5 through the drawer at a0b8h: corner 0, top edge 1 left to right, corner 2, right edge 3 downwards,
   corner 4, bottom edge 1 right to left, corner 5 where that run stopped, left edge 3 upwards. All bounds are
   unsigned words; a run that is empty leaves its counter at the start value. */
void w1_demo_draw_character_box_frame(uint16_t left, uint16_t top, uint16_t right, uint16_t bottom,
                                      uint16_t selector, uint16_t invert)
{
    uint16_t i;

    W1C_CALL(w1c_demo_cell_glyph)(left, top, 0, selector, invert, 1);
    for (i = (uint16_t)(left + 1u); i < right; ++i)
        W1C_CALL(w1c_demo_cell_glyph)(i, top, 1, selector, invert, 1);
    W1C_CALL(w1c_demo_cell_glyph)(right, top, 2, selector, invert, 1);
    for (i = (uint16_t)(top + 1u); i < bottom; ++i)
        W1C_CALL(w1c_demo_cell_glyph)(right, i, 3, selector, invert, 1);
    W1C_CALL(w1c_demo_cell_glyph)(right, bottom, 4, selector, invert, 1);
    for (i = (uint16_t)(right - 1u); i > left; --i)
        W1C_CALL(w1c_demo_cell_glyph)(i, bottom, 1, selector, invert, 1);
    W1C_CALL(w1c_demo_cell_glyph)(i, bottom, 5, selector, invert, 1);
    for (i = (uint16_t)(bottom - 1u); i > top; --i)
        W1C_CALL(w1c_demo_cell_glyph)(left, i, 3, selector, invert, 1);
}
