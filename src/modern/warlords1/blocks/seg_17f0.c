#include <stdint.h>

#include "block_words.h"

/* 17f0:000a. Cursor picture source: argument words stored at 9efch, 2540h and 2544h. */
void w1_set_cursor_picture_source(uint16_t source_word, uint16_t transparent_color, uint16_t video_preference,
                                  uint8_t *source, uint8_t *color, uint8_t *preference)
{
    w1b_put(source, 0, 0, source_word);
    w1b_put(color, 0, 0, transparent_color);
    w1b_put(preference, 0, 0, video_preference);
}

/* 17f0:01c6. Keyboard pointer fallback position: x at 24ach, y at 24aeh (one block of two words). */
void w1_set_keyboard_pointer_position(uint16_t x, uint16_t y, uint8_t *position)
{
    w1b_put(position, 0, 0, x);
    w1b_put(position, 0, 2, y);
}

/* 17f0:051e. The board pointer (x at 24a8h, y at 24aah, signed words) against a rectangle (left, top, width,
   height): the left and top edges count, the right and bottom ones do not; the sums wrap at 16 bits. */
int16_t w1_board_pointer_in_rectangle(const uint8_t *rectangle, const uint8_t *pointer)
{
    int16_t left = (int16_t)w1b_word(rectangle, 0, 0), top = (int16_t)w1b_word(rectangle, 0, 2);
    int16_t width = (int16_t)w1b_word(rectangle, 0, 4), height = (int16_t)w1b_word(rectangle, 0, 6);
    int16_t x = (int16_t)w1b_word(pointer, 0, 0), y = (int16_t)w1b_word(pointer, 0, 2);

    return (int16_t)(top <= y && y < (int16_t)(top + height) && left <= x && x < (int16_t)(left + width));
}

/* 17f0:057e. Either of the two words at 0000:00cc and 0000:00ce (the mouse interrupt vector) is nonzero. */
int16_t w1_test_either_ram_word_nonzero(const uint8_t *ram_words)
{
    return (int16_t)(w1b_word(ram_words, 0, 0) != 0 || w1b_word(ram_words, 0, 2) != 0);
}

/* 17f0:0632. The board pointer's x and y copied through two near pointers; x is stored before y is read,
   so an output aliasing the pointer words changes what y reads. */
void w1_read_board_pointer_xy(uint8_t *out_x, uint8_t *out_y, const uint8_t *pointer)
{
    w1b_put(out_x, 0, 0, w1b_word(pointer, 0, 0));
    w1b_put(out_y, 0, 0, w1b_word(pointer, 0, 2));
}

/* 17f0:0648. The same into two consecutive words of a record; returns the record's near address
   (`record_offset`, the original's pointer value, which C cannot derive from a host pointer). */
uint16_t w1_read_board_pointer_position(uint8_t *record, uint16_t record_offset, const uint8_t *pointer)
{
    w1b_put(record, 0, 0, w1b_word(pointer, 0, 0));
    w1b_put(record, 0, 2, w1b_word(pointer, 0, 2));
    return record_offset;
}

/* 17f0:065e. DGROUP offset of the selection cursor's drawing data. */
uint16_t w1_get_selection_cursor_data_offset(void)
{
    return 0x2538;
}
