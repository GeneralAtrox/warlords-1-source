#include <stdint.h>

#include "block_words.h"
#include "hooks_r5g1.h"
#include "hooks_r5_g2.h"
#include "hooks_group2.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g6.h"

/* Setup-screen text field (segment 16e8), round 8. */


/* 16e8:0272. Edit the `length` characters (at most 39) at `text` in a temporary copy (40 spaces behind them), at
   (column, row) in `colour`, one cell per character through the callback at ds:ae1e, the cell under the
   cursor flashing on every poll (16e8:089a). Printable keys (above 13h, extended keys too) replace the cell and
   move right; on the last cell the first one is accepted and later ones are refused with the feedback tone;
   Left and Backspace move left (the tone at the first cell); Right re-types the current cell (no-op for a
   zero); Home goes to the first cell; End to the cell after the last non-zero one (the last cell at the
   end; unchanged for an all-zero copy); Delete shifts the rest left. Enter pads the copy with zeros from the
   cursor on (unless it is on the first or last cell) and copies it back; Escape, Up (148h), Tab, Down (150h)
   and Shift+Tab (10fh) leave the text alone. The key that ended the edit is returned after the text is redrawn. */
uint16_t w1_edit_setup_text_field(uint8_t *text, int16_t column, uint16_t row, uint16_t length, uint16_t colour)
{
    uint8_t buffer[48];
    uint16_t position = 0;
    uint16_t blink = 0;
    uint16_t full = 0;
    uint16_t key;
    uint16_t i;

    for (i = 0; i < 48u; ++i) {
        buffer[i] = 0x20;
    }
    for (i = length; i != 0;) {
        --i;
        buffer[i] = text[i];
        W1C_CALL(w1c_pin_cell_g1)((int16_t)(i + (uint16_t)column), row, buffer[i], colour, 0, 0);
    }
    for (;;) {
        blink ^= 1u;
        W1C_CALL(w1c_pin_cell_g1)((int16_t)(position + (uint16_t)column), row, buffer[position], colour, blink, 0);
        key = W1C_CALL(w1c_poll_setup_key_g6)(0);
        W1C_CALL(w1c_pin_cell_g1)((int16_t)(position + (uint16_t)column), row, buffer[position], colour, 0, 0);
        if (key == 0x1b || key == 0x148 || key == 9 || key == 0x150 || key == 0x10f) {
            break;
        }
        if (key == 0xd) {
            if (position != 0 && (uint16_t)(length - 1u) != position) {
                for (i = position; i < length; ++i) {
                    buffer[i] = 0;
                }
            }
            for (i = 0; i < length; ++i) {
                text[i] = buffer[i];
            }
            break;
        }
        if (key == 0x14d) {
            key = buffer[position];
        }
        if (key == 0x14f) {
            uint16_t end = length;

            while (end != 0 && buffer[end - 1u] == 0) {
                --end;
            }
            if (end == 0) {
                continue;
            }
            position = end;
            if ((uint16_t)(length - 1u) == (uint16_t)(end - 1u)) {
                position = (uint16_t)(end - 1u);
            }
            blink = 0;
        } else if (key == 0x153) {
            for (i = position; i < length; ++i) {
                buffer[i] = buffer[i + 1u];
                W1C_CALL(w1c_pin_cell_g1)((int16_t)(i + (uint16_t)column), row, buffer[i], colour, 0, 0);
            }
        } else if (key == 0x147) {
            position = 0;
            blink = 0;
        } else if (key == 0x14b || key == 8) {
            blink = 0;
            if (position == 0) {
                W1C_CALL(w1c_play_feedback_tone_g1)();
            } else {
                --position;
            }
        } else if (key > 0x13) {
            blink = 0;
            buffer[position] = (uint8_t)key;
            W1C_CALL(w1c_pin_cell_g1)((int16_t)(position + (uint16_t)column), row, buffer[position], colour, 0, 0);
            if ((uint16_t)(length - 1u) == position) {
                if (full == 0) {
                    full = 1;
                } else {
                    W1C_CALL(w1c_play_feedback_tone_g1)();
                }
            } else {
                ++position;
            }
        }
    }
    for (i = 0; i < length; ++i) {
        W1C_CALL(w1c_pin_cell_g1)((int16_t)(i + (uint16_t)column), row, (int16_t)(int8_t)text[i], colour, 0, 0);
    }
    return key;
}
