#include <stdint.h>

#include "block_io.h"
#include "hooks_r5g1.h"

/* 16e8: text-cell drawing runs and EGA rectangle fills. The cell drawing callback is a far pointer at ds:ae1e
   that the program loads at run time; the specs pin it to original code. It takes (column, row, code, option
   a, option b, flag). */

static uint16_t word_at(const uint8_t *block)
{
    return (uint16_t)(block[0] | ((uint16_t)block[1] << 8));
}

static void put_word(uint8_t *block, uint16_t value)
{
    block[0] = (uint8_t)value;
    block[1] = (uint8_t)(value >> 8);
}

/* 16e8:014c. Cell code 3 down the column `column` for each row from `first` to `last` (unsigned compare). */
void w1_draw_vertical_cell_run(int16_t column, uint16_t first, uint16_t last, uint16_t option_a, uint16_t option_b)
{
    for (; first <= last; first = (uint16_t)(first + 1u)) {
        W1C_CALL(w1c_pin_cell_g1)(column, first, 3, option_a, option_b, 1);
    }
}

/* 16e8:018a. Cell code 1 along the row `row` for each column from `first` to `last` (unsigned compare). */
void w1_draw_horizontal_cell_run(uint16_t first, uint16_t row, uint16_t last, uint16_t option_a, uint16_t option_b)
{
    for (; first <= last; first = (uint16_t)(first + 1u)) {
        W1C_CALL(w1c_pin_cell_g1)((int16_t)first, row, 1, option_a, option_b, 1);
    }
}

/* 16e8:01c4. `width` cells along a row: the text's characters (sign-extended), then spaces after its NUL. */
void w1_draw_fixed_width_text(int16_t column, uint16_t row, const uint8_t *text, uint16_t option_a,
                              uint16_t option_b, uint16_t width)
{
    uint16_t i;

    for (i = 0; i < width; i++) {
        if (*text == 0) {
            W1C_CALL(w1c_pin_cell_g1)((int16_t)(i + (uint16_t)column), row, 0x20, option_a, option_b, 0);
        } else {
            W1C_CALL(w1c_pin_cell_g1)((int16_t)(i + (uint16_t)column), row, (int8_t)*text, option_a, option_b, 0);
            text++;
        }
    }
}

/* 16e8:022a. Up to 40 characters of the text, one cell each, stopping at the NUL. */
void w1_draw_text_at_character_position(int16_t column, uint16_t row, const uint8_t *text, uint16_t option_a,
                                        uint16_t option_b)
{
    int16_t count = 0;

    do {
        if (*text == 0) {
            return;
        }
        W1C_CALL(w1c_pin_cell_g1)(column, row, (int8_t)*text, option_a, option_b, 0);
        text++;
        column = (int16_t)(column + 1);
        count++;
    } while (count != 0x28);
}

/* 16e8:0cc2. `value` as five decimal digits drawn right-aligned in `width` cells (width 5 or less is drawn;
   a larger or non-positive width draws nothing): leading zeros show as spaces except the units digit. */
void w1_draw_unsigned_decimal_field(int16_t column, uint16_t row, uint16_t value, int16_t width,
                                    uint16_t option_a, uint16_t option_b)
{
    uint8_t digits[5];
    uint16_t divisor = 10000;
    uint16_t i;
    int16_t offset = 0;
    int16_t seen = 0;

    for (i = 0; i < 5; i++) {
        uint16_t digit = (uint16_t)(value / divisor);

        digits[i] = (uint8_t)(digit + '0');
        value = (uint16_t)(value - digit * divisor);
        divisor = (uint16_t)(divisor / 10u);
    }
    for (i = (uint16_t)(5 - (uint16_t)width); i < 5; i++) {
        if (i == 4 || digits[i] != '0' || seen != 0) {
            W1C_CALL(w1c_pin_cell_g1)((int16_t)(column + offset), row, (int8_t)digits[i], option_a, option_b, 0);
            seen = 1;
        } else {
            W1C_CALL(w1c_pin_cell_g1)((int16_t)(column + offset), row, 0x20, option_a, option_b, 0);
        }
        offset++;
    }
}

/* 16e8:0966. Seed the generator from the clock helper (39e5:27d4: date and time) shifted right once, then add
   four successive random values to the setup state words at ds:2492, 2494, b260 and 9efa. */
void w1_seed_random_and_mix_setup_state(uint8_t *state_2492, uint8_t *state_2494, uint8_t *state_b260,
                                        uint8_t *state_9efa)
{
    uint16_t seed = W1C_CALL(w1c_srand_source_g1)(0);

    W1C_CALL(w1c_ms_srand_g1)((uint16_t)(seed >> 1));
    put_word(state_2492, (uint16_t)(word_at(state_2492) + W1C_CALL(w1c_ms_rand_g1)()));
    put_word(state_2494, (uint16_t)(word_at(state_2494) + W1C_CALL(w1c_ms_rand_g1)()));
    put_word(state_b260, (uint16_t)(word_at(state_b260) + W1C_CALL(w1c_ms_rand_g1)()));
    put_word(state_9efa, (uint16_t)(word_at(state_9efa) + W1C_CALL(w1c_ms_rand_g1)()));
}

/* Signed divide by 8 the way the original computes it: |v| shifted right arithmetically, then negated. */
static uint16_t byte_column(uint16_t coordinate)
{
    uint16_t sign = (coordinate & 0x8000u) != 0 ? 0xffffu : 0;
    uint16_t magnitude = (uint16_t)((coordinate ^ sign) - sign);
    uint16_t shifted = (uint16_t)(magnitude >> 3);

    if ((magnitude & 0x8000u) != 0) {
        shifted |= 0xe000u;
    }
    return (uint16_t)((shifted ^ sign) - sign);
}

static int mask_index(uint16_t coordinate)
{
    return (int)(int16_t)coordinate % 8;
}

/* 16e8:0d78. Fill the rows top..bottom between x = left and x = right (EGA write mode 2, all planes): the left
   edge byte through the mask table at ds:2498 (indexed by left mod 8), full bytes between, the right edge byte
   through the table at ds:24a0 (right mod 8, signed). `masks` is the DGROUP block from offset 2491h; the row
   byte offsets are the word table at ds:b392, the picture descriptor's word +16h the base and its word +18h
   the segment (`segment`). Nothing is drawn when the right edge is more than eight pixels left of the left. */
void w1_fill_ega_rectangle_with_edge_masks(uint16_t left, int16_t top, uint16_t right, int16_t bottom,
                                           uint8_t color, const uint8_t *masks, const uint8_t *display,
                                           const uint8_t *row_offsets, uint8_t *segment)
{
    uint16_t right_column = byte_column(right);
    uint16_t middle = (uint16_t)(right_column - byte_column((uint16_t)(left + 8u)));
    uint16_t rows;

    if ((middle & 0x8000u) != 0) {
        return;
    }
    w1_port_out(0x3ce, 5, 1);
    w1_port_out(0x3cf, 2, 1);
    w1_port_out(0x3c4, 2, 1);
    w1_port_out(0x3c5, 0x0f, 1);
    w1_port_out(0x3ce, 8, 1);
    rows = (uint16_t)((uint16_t)bottom - (uint16_t)top + 1u);
    if (rows != 0) {
        uint8_t right_mask = masks[15 + mask_index(right)];
        uint8_t left_mask = masks[7 + mask_index(left)];
        uint16_t left_column = byte_column(left);
        uint16_t row = (uint16_t)((uint16_t)top * 2u);

        do {
            uint16_t offset = (uint16_t)(word_at(row_offsets + row) + word_at(display + 0x16) + left_column);
            uint16_t remaining = middle;

            w1_port_out(0x3cf, left_mask, 1);
            segment[offset] = color;
            w1_port_out(0x3cf, 0xff, 1);
            while (remaining != 0) {
                offset = (uint16_t)(offset + 1u);
                segment[offset] = color;
                remaining--;
            }
            w1_port_out(0x3cf, right_mask, 1);
            offset = (uint16_t)(word_at(row_offsets + row) + word_at(display + 0x16) + right_column);
            row = (uint16_t)(row + 2u);
            segment[offset] = color;
            rows--;
        } while (rows != 0);
    }
    W1C_CALL(w1c_reset_ega_write_state_g1)();
}

/* 16e8:0f10. Fill the inclusive cell rectangle (cells are 8x8 pixels): with the display word zero (EGA) in
   write mode 2 with colour `color`, otherwise with the byte 3845:035e makes of it. The width in bytes is
   cells*8 shifted right by the shift byte at ds:b8a2; rows come from the table at ds:b392. */
void w1_fill_character_cell_rectangle(int16_t left, int16_t top, int16_t right, int16_t bottom, uint16_t color,
                                      const uint8_t *display, const uint8_t *row_offsets, const uint8_t *shift_byte,
                                      uint8_t *segment)
{
    int16_t cells = (int16_t)((uint16_t)right - (uint16_t)left + 1u);
    int16_t cell_rows = (int16_t)((uint16_t)bottom - (uint16_t)top + 1u);
    uint16_t height, width, row, column;
    uint8_t shift, fill;
    int ega;

    if (cells <= 0 || cell_rows <= 0) {
        return;
    }
    height = (uint16_t)((uint16_t)cell_rows * 8u);
    shift = (uint8_t)(*shift_byte & 0x1fu);
    width = (uint16_t)((uint16_t)cells * 8u);
    width = (uint16_t)(shift < 16 ? (int16_t)width >> shift : ((int16_t)width < 0 ? -1 : 0));
    ega = word_at(display) == 0;
    if (ega) {
        w1_port_out(0x3ce, 5, 1);
        w1_port_out(0x3cf, 2, 1);
        w1_port_out(0x3c4, 2, 1);
        w1_port_out(0x3c5, 0x0f, 1);
        w1_port_out(0x3ce, 8, 1);
        w1_port_out(0x3cf, 0xff, 1);
        column = (uint16_t)left;
        fill = (uint8_t)color;
    } else {
        fill = (uint8_t)W1C_CALL(w1c_fill_color_g1)(color);
        column = (uint16_t)(shift < 16 ? (uint16_t)((uint16_t)left * 8u) >> shift : 0);
    }
    row = (uint16_t)((uint16_t)top * 16u);
    while (height != 0) {
        uint16_t offset = (uint16_t)(word_at(row_offsets + row) + word_at(display + 0x16) + column);
        uint16_t remaining = width;

        row = (uint16_t)(row + 2u);
        while (remaining != 0) {
            segment[offset] = fill;
            offset = (uint16_t)(offset + 1u);
            remaining--;
        }
        height--;
    }
    if (ega) {
        W1C_CALL(w1c_reset_ega_write_state_g1)();
    }
}
