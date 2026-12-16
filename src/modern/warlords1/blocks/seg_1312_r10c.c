#include <stdint.h>

#include "hooks_r10c.h"

/* War notice (segment 1312), round 10 batch c. Block form from the disassembly. */

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

static void set_word(uint8_t *at, uint16_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
}

/* 1312:2016 draw_war_notice. Saves the pointer shape (31e1:051a). With a text it hides the pointer, measures
   the text (3587:02e0), sets the font (ds:25e6), clears the caption and draws the text centred on x 320 at y
   178, then restores the pointer. Shape 14 (31e1:04e0(14, 999)), input flushed (16e8:0858), then waits for an
   event (3457:0040(170L, event)); ds:08c6 = 1 when it was key 1bh (kind 7), else 0. With a text the caption is
   cleared again; the saved shape comes back. */
void w1_draw_war_notice_r10c(uint16_t text, const uint8_t *font, uint8_t *escape)
{
    int16_t width = 0;
    int16_t height = 0;
    uint8_t event[16] = {0};
    int16_t saved = W1C_CALL(w1c_get_cursor_r10c)();

    if (text != 0) {
#ifndef W1C_DEMO_102
        W1C_CALL(w1c_hide_pointer_r10a)();
#endif
        W1C_CALL(w1c_measure_text_r10a)(text, &width, &height);
        W1C_CALL(w1c_set_font_r10a)(word_at(font));
        W1C_CALL(w1c_clear_caption_r10a)();
        W1C_CALL(w1c_draw_text_r10a)((int16_t)(0x140 - width / 2), 0xb2, text);
#ifndef W1C_DEMO_102
        W1C_CALL(w1c_restore_pointer_r10a)();
#endif
    }
    W1C_CALL(w1c_set_cursor_r10c)(0xe, 0x3e7);
    W1C_CALL(w1c_flush_input_r10c)();
    W1C_CALL(w1c_wait_event_r10c)(0xaa, 0, event);
    set_word(escape, (uint16_t)(word_at(event) == 7 && word_at(event + 2) == 0x1b));
    if (text != 0) {
        W1C_CALL(w1c_clear_caption_r10a)();
    }
    W1C_CALL(w1c_set_cursor_r10c)(saved, 0x3e7);
}
