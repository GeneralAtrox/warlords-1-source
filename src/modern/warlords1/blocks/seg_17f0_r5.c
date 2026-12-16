#include <stdint.h>
#include "block_edition.h"

#include "block_io.h"
#include "hooks_group2.h"
#include "hooks_r5g1.h"

/* 17f0: the board pointer. State words: x at ds:24a8 and y at 24aa (where it is drawn), the hide depth at
   24b0, the mouse-present flag at 24b4, the saved-background picture at ds:24b6 and the screen at ds:880e. The
   blits (ds:a6b0: source, source x, source y, width, height, destination, destination x, destination y) and
   the masked draw (ds:b7d8: the same eight, then mask, mask x, mask y) are far pointers the program loads at
   run time; the specs pin them to original code. */

void w1_wait_for_vertical_retrace(void);

static uint16_t word_at(const uint8_t *block)
{
    return (uint16_t)(block[0] | ((uint16_t)block[1] << 8));
}

static void put_word(uint8_t *block, uint16_t value)
{
    block[0] = (uint8_t)value;
    block[1] = (uint8_t)(value >> 8);
}

/* 17f0:012c. Mouse driver set-up for the pointer picture `cursor` (width at +4, height at +6): motion ratios
   from the screen descriptor `display` (width +4, height +6, scale at ds:b05e) and limits that keep the whole
   picture on screen; the aspect word at ds:871a scales the bottom limit when zero. */
void w1_configure_board_pointer_motion(const uint8_t *cursor, const uint8_t *aspect, const uint8_t *display,
                                       const uint8_t *scale)
{
    uint16_t divisor = (uint16_t)(word_at(display + 4) * word_at(scale));
    uint16_t bottom;

    W1C_CALL(w1c_mouse_ratio_g1)((uint16_t)(0x1400u / divisor), (uint16_t)(word_at(display + 6) / 0x14u));
    bottom = (uint16_t)(word_at(display + 6) - word_at(cursor + 6));
    if (word_at(aspect) == 0) {
        bottom = (uint16_t)(bottom * word_at(scale));
    }
    W1C_CALL(w1c_mouse_limits_g1)(0, 0, (int16_t)((uint16_t)(word_at(display + 4) - word_at(cursor + 4)) *
                                                  word_at(scale)),
                                  (int16_t)bottom);
}

/* 17f0:01d8. Refresh the pointer: take the new position from the mouse driver (36e6:0014) when ds:24b4 is
   nonzero, else from the keyboard position at 24ac/24ae; when it moved and the hide depth (24b0) is zero, wait
   for vertical retrace if the graphics flag (8712) is set, put back the old background, save the new one,
   draw the pointer and store the new position. */
void w1_update_board_pointer_position(const uint8_t *mouse_flag, const uint8_t *keyboard, uint8_t *new_position,
                                      uint8_t *old_position, const uint8_t *depth, const uint8_t *graphics_flag,
                                      const uint8_t *size)
{
    if (word_at(mouse_flag) == 0) {
        put_word(new_position, word_at(keyboard));
        put_word(new_position + 2, word_at(keyboard + 2));
    } else {
        W1C_CALL(w1c_mouse_state_g1)(new_position, new_position + 2);
    }
    if ((word_at(new_position) != word_at(old_position) || word_at(new_position + 2) != word_at(old_position + 2)) &&
        word_at(depth) == 0) {
        if (word_at(graphics_flag) != 0) {
            w1_wait_for_vertical_retrace();
        }
        W1C_CALL(w1c_pin_blit8_g1)(W1C_ADDR(0x24b6, 0x1bb0), 0, 0, (int16_t)word_at(size), (int16_t)word_at(size + 2), W1C_SCREEN,
                                   (int16_t)(word_at(old_position) & 0xfff8u), (int16_t)word_at(old_position + 2));
        W1C_CALL(w1c_pin_blit8_g1)(W1C_SCREEN, (int16_t)(word_at(new_position) & 0xfff8u), (int16_t)word_at(new_position + 2),
                                   (int16_t)word_at(size), (int16_t)word_at(size + 2), W1C_ADDR(0x24b6, 0x1bb0), 0, 0);
        W1C_CALL(w1c_draw_pointer_g1)(word_at(new_position), word_at(new_position + 2));
        put_word(old_position, word_at(new_position));
        put_word(old_position + 2, word_at(new_position + 2));
    }
}

/* 17f0:0486. Lower the hide depth (16-bit); below one, put the saved background... as a copy from the screen
   position (x aligned down to 8) into the saved picture, then draw the pointer. */
void w1_restore_board_pointer_after_redraw(uint8_t *depth, const uint8_t *position, const uint8_t *size)
{
    uint16_t value = (uint16_t)(word_at(depth) - 1u);

    put_word(depth, value);
    if ((int16_t)value < 1) {
        W1C_CALL(w1c_pin_blit8_g1)(W1C_SCREEN, (int16_t)(word_at(position) & 0xfff8u), (int16_t)word_at(position + 2),
                                   (int16_t)word_at(size), (int16_t)word_at(size + 2), W1C_ADDR(0x24b6, 0x1bb0), 0, 0);
        W1C_CALL(w1c_draw_pointer_g1)(word_at(position), word_at(position + 2));
    }
}

/* 17f0:04c6. Raise the hide depth; when it was zero, restore the saved background over the pointer. */
void w1_hide_board_pointer_for_redraw(uint8_t *depth, const uint8_t *position, const uint8_t *size)
{
    uint16_t old = word_at(depth);

    put_word(depth, (uint16_t)(old + 1u));
    if (old == 0) {
        W1C_CALL(w1c_pin_blit8_g1)(W1C_ADDR(0x24b6, 0x1bb0), 0, 0, (int16_t)word_at(size), (int16_t)word_at(size + 2), W1C_SCREEN,
                                   (int16_t)(word_at(position) & 0xfff8u), (int16_t)word_at(position + 2));
    }
}

/* 17f0:04f8. With the redraw guard (ds:24b4) set, hide the pointer when it is inside `rectangle` and already
   hidden at least once (depth 24b0 nonzero). */
void w1_hide_board_pointer_inside_redraw(uint64_t *rectangle, const uint8_t *guard, const uint8_t *depth)
{
    if (word_at(guard) != 0) {
        int16_t inside = W1C_CALL(w1c_board_pointer_in_rectangle_g2)(rectangle);

        if (inside != 0 && word_at(depth) != 0) {
            W1C_CALL(w1c_hide_pointer_g1)();
        }
    }
}

/* 17f0:0554. The mouse driver's button mask (low three bits), or zero when the mouse flag (ds:24b4) is clear. */
uint16_t w1_read_board_mouse_buttons(const uint8_t *mouse_flag)
{
    uint8_t x[2];
    uint8_t y[2];

    if (word_at(mouse_flag) == 0) {
        return 0;
    }
    return (uint16_t)(W1C_CALL(w1c_mouse_state_g1)(x, y) & 7u);
}

/* 17f0:05ac. Draw the pointer at (x, y): the pre-shifted image for x mod 8 (each image is ds:24d4 + 8 wide in
   the strip), through the masked draw; x is aligned down to 8 and the width rounded up to 16. */
void w1_draw_board_pointer(uint16_t x, uint16_t y, const uint8_t *size, const uint8_t *image_width)
{
    uint16_t strip = (uint16_t)((x & 7u) * (uint16_t)(word_at(image_width) + 8u));

    W1C_CALL(w1c_pin_blit11_g1)(W1C_ADDR(0x24d8, 0x1bd2), (int16_t)strip, 0, (int16_t)((word_at(size) + 0xfu) & 0xfff0u),
                                (int16_t)word_at(size + 2), W1C_SCREEN, (int16_t)(x & 0xfff8u), (int16_t)y, W1C_ADDR(0x2514, 0x1c0e),
                                (int16_t)strip, 0);
}

/* 17f0:0608. When the pointer is outside `rectangle`, hide it, set the mouse position and show it again. */
void w1_move_pointer_into_rectangle(uint64_t *rectangle, uint16_t x, uint16_t y)
{
    if (W1C_CALL(w1c_board_pointer_in_rectangle_g2)(rectangle) == 0) {
        W1C_CALL(w1c_hide_pointer_g1)();
        W1C_CALL(w1c_mouse_position_g1)((int16_t)x, (int16_t)y);
        W1C_CALL(w1c_restore_pointer_g1)();
    }
}
