#include <stdint.h>

#include "block_hooks.h"
#include "block_words.h"

/* The bitmap font (segment 3587). Each function takes the DGROUP block from 0xae2e (`dgroup`): the active
   context cell, the context it points at, the font pointer at context+0x3e and the font record (+0x0a first
   code, +0x0c last index, +0x10 width table, +0x12 line height, +0x14 flags) are all read through it.
   `class_table` is the character class table, anchored at 0x8e07, that w1_get_bitmap_glyph_index reads. */
#define W1_CELL 0xae2eu

int16_t w1_get_bitmap_glyph_index(int16_t code, const uint8_t *class_table, const uint8_t *font_state);

static uint16_t active_font(const uint8_t *dgroup)
{
    const uint16_t context = w1b_word(dgroup, W1_CELL, W1_CELL);
    return w1b_word(dgroup, W1_CELL, (uint16_t)(context + 0x3eu));
}

/* 3587:0280. The width byte of a character's glyph. */
uint8_t w1_get_bitmap_glyph_width(int16_t code, const uint8_t *class_table, const uint8_t *dgroup)
{
    const uint16_t index = (uint16_t)w1_get_bitmap_glyph_index(code, class_table, dgroup);
    const uint16_t widths = w1b_word(dgroup, W1_CELL, (uint16_t)(active_font(dgroup) + 0x10u));

    return dgroup[(int32_t)(uint16_t)(widths + index) - (int32_t)W1_CELL];
}

/* 3587:02a2 */
uint16_t w1_get_bitmap_font_height(const uint8_t *dgroup)
{
    return w1b_word(dgroup, W1_CELL, (uint16_t)(active_font(dgroup) + 0x12u));
}

/* 3587:02b0. The summed glyph widths of a NUL-terminated string (characters are signed). */
int16_t w1_get_bitmap_text_width(const uint8_t *text, const uint8_t *class_table, const uint8_t *dgroup)
{
    uint16_t width = 0;

    for (; *text != 0; ++text) {
        width = (uint16_t)(width + (uint16_t)w1_get_bitmap_glyph_width((int16_t)(int8_t)*text, class_table, dgroup));
    }
    return (int16_t)width;
}

/* 3587:02e0. Stores the string's width and the font's line height. */
void w1_measure_bitmap_text(const uint8_t *text, uint8_t *width_out, uint8_t *height_out,
                            const uint8_t *class_table, const uint8_t *dgroup)
{
    const uint16_t width = (uint16_t)w1_get_bitmap_text_width(text, class_table, dgroup);
    const uint16_t height = w1_get_bitmap_font_height(dgroup);

    width_out[0] = (uint8_t)width;
    width_out[1] = (uint8_t)(width >> 8);
    height_out[0] = (uint8_t)height;
    height_out[1] = (uint8_t)(height >> 8);
}

/* 3587:03c4. A near block (0 for none) whose byte +0x14 has bit 0 set goes back to the near heap through the
   original's free (39e5:1d0a). `mem` is the DGROUP block from 0xc000 that holds it. */
W1C_CALLEE(void, w1c_free_near_heap_block, (uint16_t block));

void w1_free_flagged_near_block(uint16_t record, uint8_t *mem)
{
    if (record != 0 && (mem[(int32_t)(uint16_t)(record + 0x14u) - 0xc000L] & 1u) != 0) {
        W1C_CALL(w1c_free_near_heap_block)(record);
    }
}
