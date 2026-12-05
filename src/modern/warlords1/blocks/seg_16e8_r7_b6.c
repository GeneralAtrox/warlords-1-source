#include <stdint.h>

#include "block_words.h"
#include "hooks_r5g1.h"
#include "hooks_r6g1.h"
#include "hooks_r5_g2.h"
#include "hooks_group2.h"
#include "hooks_r7_g6.h"

/* Setup-screen key input (segment 16e8), round 7. */

/* 16e8:089a. Poll for a setup key: until a key arrives, 20000 polls have run or the clock has moved six seconds
   (the elapsed milliseconds times ten, 16 bits, over 1000). Each poll tests for a key (39e5:23a2); a ready key is
   read (39e5:23b6): a nonzero value is kept as the last ordinary key (ds:b260), zero is an extended key whose
   second read gets bit 8. Every poll mixes the setup state (16e8:09b4). Escape sets the cancel word (ds:08c6);
   Ctrl+F (6) flips the byte at ds:08c8, sounds the feedback tone and returns 0. */
uint16_t w1_poll_setup_key_with_feedback(uint8_t *cancel, uint8_t *input_flag, uint8_t *last_key)
{
    uint16_t key = 0;
    uint16_t polls = 0;
    uint8_t seen = 0;
    const uint16_t start = (uint16_t)W1C_CALL(w1c_elapsed_milliseconds_g6)();

    do {
        uint16_t now;

        if (W1C_CALL(w1c_key_waiting_g6)() != 0) {
            key = W1C_CALL(w1c_read_key_g6)();
            seen = (uint8_t)(seen + 1);
            if (key == 0) {
                key = (uint16_t)(W1C_CALL(w1c_read_key_g6)() | 0x100u);
            } else {
                w1b_put(last_key, 0xb260u, 0xb260u, key);
            }
        }
        (void)W1C_CALL(w1c_mix_setup_poll_state_g2)(0xff);
        polls++;
        now = (uint16_t)W1C_CALL(w1c_elapsed_milliseconds_g6)();
        if ((uint16_t)((uint16_t)(now - start) * 10u) / 1000u >= 6u || polls == 20000u || seen != 0) {
            break;
        }
    } while (1);
    if (key == 0x1bu) {
        w1b_put(cancel, 0x8c6u, 0x8c6u, 1);
    } else if (key == 6u) {
        input_flag[0] = (uint8_t)(input_flag[0] ^ 1u);
        W1C_CALL(w1c_play_feedback_tone_g1)();
        key = 0;
    }
    return key;
}

/* Draw the digits of a field: each cell from the first of `width` positions; a leading zero shows as a space
   except the units digit. `blink` is the cell callback's inverse flag. */
static void draw_digits(const uint8_t *digits, int16_t column, uint16_t row, int16_t width, uint16_t colour,
                        uint16_t blink)
{
    uint16_t shown = 0;
    int16_t offset = 0;
    uint16_t index;

    for (index = (uint16_t)(5u - (uint16_t)width); index < 5u; index++) {
        if (index == 4 || digits[index] != '0' || shown != 0) {
            W1C_CALL(w1c_pin_cell_g1)((int16_t)(column + offset), row, (int8_t)digits[index], colour, blink, 0);
            shown = 1;
        } else {
            W1C_CALL(w1c_pin_cell_g1)((int16_t)(column + offset), row, 0x20, colour, blink, 0);
        }
        offset++;
    }
}

/* The run-time's atoi (39e5:20cc): leading blanks, an optional sign, digits. The five digits here need no sign. */
static uint16_t digits_value(const uint8_t *text)
{
    uint16_t value = 0;
    uint16_t at;

    for (at = 0; at < 5u; at++) {
        value = (uint16_t)(value * 10u + (uint16_t)(text[at] - '0'));
    }
    return value;
}

/* 16e8:09fc. Edit the unsigned value at `value` (at most `maximum`) in a field of `width` cells at (column, row),
   five decimal digits in `colour`, the digits flashing on every poll. A digit key shifts that digit in from the
   right (the first one clears the others) and is refused with the feedback tone when the new number exceeds the
   maximum; Backspace or Delete shifts a zero in; Space and Home restore the original digits. Enter stores the
   number; Escape, Up (148h), Tab, Down (150h) and Shift+Tab (10fh) restore the original digits. The key that ended
   the edit is returned, the field redrawn without the flash. The cells are drawn through the callback at ds:ae1e. */
uint16_t w1_edit_setup_unsigned_field(uint8_t *value, uint16_t maximum, int16_t column, uint16_t row,
                                      int16_t width, uint16_t colour)
{
    uint8_t shown[6], original[6], typed[6];
    uint16_t number = w1b_word(value, 0, 0);
    uint16_t divisor = 10000;
    uint16_t blink = 0;
    int16_t started = 0;
    uint16_t key;
    int index;

    shown[5] = original[5] = typed[5] = 0;
    for (index = 0; index < 5; index++) {
        uint8_t digit = (uint8_t)(number / divisor + '0');

        shown[index] = original[index] = typed[index] = digit;
        number = (uint16_t)(number - (uint16_t)((number / divisor) * divisor));
        divisor = (uint16_t)(divisor / 10u);
    }
    for (;;) {
        blink ^= 1u;
        draw_digits(shown, column, row, width, colour, blink);
        key = W1C_CALL(w1c_poll_setup_key_g6)(0);
        if (key == 0x1b || key == 0x148 || key == 9 || key == 0x150 || key == 0x10f) {
            for (index = 0; index < 5; index++) {
                shown[index] = original[index];
            }
            break;
        }
        if (key == 0xd) {
            w1b_put(value, 0, 0, digits_value(shown));
            break;
        }
        if (key == 0x20 || key == 0x147) {
            started = 0;
            for (index = 0; index < 5; index++) {
                shown[index] = original[index];
                typed[index] = original[index];
            }
        } else if (key == 8 || key == 0x153) {
            for (index = 4; index > 0; index--) {
                shown[index] = shown[index - 1];
                typed[index] = typed[index - 1];
            }
            shown[0] = '0';
            typed[0] = '0';
        } else if (key < 0x3a && key > 0x2f) {
            blink = 0;
            if (started == 0) {
                for (index = 0; index < 5; index++) {
                    typed[index] = '0';
                }
                started = 1;
            } else {
                for (index = 1; index < 5; index++) {
                    typed[index - 1] = typed[index];
                }
            }
            typed[4] = (uint8_t)key;
            if (digits_value(typed) <= maximum) {
                for (index = 0; index < 5; index++) {
                    shown[index] = typed[index];
                }
            } else {
                for (index = 0; index < 5; index++) {
                    typed[index] = shown[index];
                }
                W1C_CALL(w1c_play_feedback_tone_g1)();
            }
        }
    }
    draw_digits(shown, column, row, width, colour, 0);
    return key;
}
