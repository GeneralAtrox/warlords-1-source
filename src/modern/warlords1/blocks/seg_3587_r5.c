#include <stdint.h>
#include "block_edition.h"

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"

/* Bitmap font drawing (segment 3587). `dgroup` is the DGROUP block from 0xae2e: the active-context cell, the context
   (+0x3e the font record pointer) and the font record: +0 picture, +2 and +4 the glyph sheet origin, +6 sheet width,
   +0xa first code, +0xc last index, +0xe cell width, +0x10 the width table, +0x12 line height, +0x14 flags, +0x16
   background ink. `class_table` is the character class table anchored at 0x8e07. */
#define W1_CELL 0xae2eu

int16_t w1_get_bitmap_glyph_index(int16_t code, const uint8_t *class_table, const uint8_t *font_state);
int16_t w1_get_bitmap_text_width(const uint8_t *text, const uint8_t *class_table, const uint8_t *dgroup);

static uint16_t word_at(const uint8_t *dgroup, uint16_t address)
{
    return w1b_word(dgroup, W1_CELL, address);
}

static uint16_t font_record(const uint8_t *dgroup)
{
    return word_at(dgroup, (uint16_t)(word_at(dgroup, W1_CELL) + 0x3eu));
}

/* 3587:00a2. Draw one character at (x, y): the glyph's cell on the font sheet, (index % columns) * cell width and
   (index / columns) * line height from the sheet origin, columns = sheet width / cell width (signed), as wide as its
   width-table byte and one line high, copied to the window (34ef:0070). Returns x plus that width. */
int16_t w1_draw_bitmap_glyph(int16_t x, int16_t y, int16_t code, const uint8_t *class_table, const uint8_t *dgroup)
{
    uint64_t rectangle = 0;
    const uint16_t font = font_record(dgroup);
    const int16_t index = w1_get_bitmap_glyph_index(code, class_table, dgroup);
    const int16_t columns = (int16_t)(word_at(dgroup, (uint16_t)(font + 6u)) / (int16_t)word_at(dgroup, (uint16_t)(font + 0xeu)));
    const uint8_t width = dgroup[(int32_t)(uint16_t)(word_at(dgroup, (uint16_t)(font + 0x10u)) + (uint16_t)index) - (int32_t)W1_CELL];
    const uint16_t height = word_at(dgroup, (uint16_t)(font + 0x12u));

    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(
        &rectangle,
        (uint16_t)((uint16_t)(index % columns) * word_at(dgroup, (uint16_t)(font + 0xeu)) + word_at(dgroup, (uint16_t)(font + 2u))),
        (uint16_t)((uint16_t)(index / columns) * height + word_at(dgroup, (uint16_t)(font + 4u))), width, height);
    W1C_CALL(w1c_copy_picture_to_window_g2)(word_at(dgroup, font), &rectangle, x, y);
    return (int16_t)(width + (uint16_t)x);
}

/* 3587:0138. A NUL-terminated string at y, glyph by glyph (signed characters) through 3587:00a2; returns the final x. */
int16_t w1_draw_bitmap_text(int16_t x, int16_t y, const uint8_t *text)
{
    for (; *text != 0; ++text) {
        x = W1C_CALL(w1c_draw_glyph_g2)(x, y, (int16_t)(int8_t)*text);
    }
    return x;
}

/* 3587:0362. A background span of the font's line height and ink (+0x12, +0x16) for a text field: nothing for width 0;
   otherwise the rectangle (x, y, width, height) moved from the window to the screen by the context origin (34b7:033c)
   and filled on the screen picture 880eh (34ef:0372). Returns x plus the width. */
int16_t w1_fill_bitmap_text_background_span(int16_t x, int16_t y, int16_t width, const uint8_t *dgroup)
{
    uint64_t rectangle = 0;
    const uint16_t font = font_record(dgroup);

    if (width == 0) {
        return x;
    }
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, (uint16_t)x, (uint16_t)y, (uint16_t)width,
                                               word_at(dgroup, (uint16_t)(font + 0x12u)));
    W1C_CALL(w1c_window_rectangle_to_screen_g2)(&rectangle);
    W1C_CALL(w1c_fill_picture_rectangle_g2)(W1C_SCREEN, &rectangle, word_at(dgroup, (uint16_t)(font + 0x16u)));
    return (int16_t)((uint16_t)x + (uint16_t)width);
}

/* 3587:01a4. The number in decimal (39e5:216c itoa, radix 10); if it is wider than the field, only the field is
   filled; otherwise the rest of the field is filled first (3587:0362) and the number is drawn right after it
   (3587:0138), so it ends at the field's right edge. */
void w1_draw_right_aligned_bitmap_number(int16_t x, int16_t y, int16_t value, int16_t field,
                                         const uint8_t *class_table, const uint8_t *dgroup)
{
    uint8_t text[8] = {0};
    int16_t width;

    (void)W1C_CALL(w1c_itoa_g2)(value, text, 10);
    width = w1_get_bitmap_text_width(text, class_table, dgroup);
    if (field < width) {
        (void)W1C_CALL(w1c_fill_text_background_g2)(x, y, field);
        return;
    }
    x = W1C_CALL(w1c_fill_text_background_g2)(x, y, (int16_t)(field - width));
    (void)W1C_CALL(w1c_draw_text_g2)(x, y, text);
}
