#include <stdint.h>

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"
#include "hooks_r6_g2.h"
#include "hooks_r7_g4.h"
#include "hooks_r7_g5.h"

/* 1fb6:eff6: measure the text at a DGROUP address (width and height through the two pointers). */
W1C_CALLEE_HOOK(void, w1c_measure_text_word_d3b, (uint16_t text, int16_t *width, int16_t *height))

/* 1000:58e2 (500 bytes). Draws one Warlords I Demo 1.02 board button; `button` is its 0x16-byte record (variant
   +2, state +4, x +8, y +a, width +c, height +e, focus point +10 and +12, label address +14). `table` is the
   picture-rectangle table at DGROUP 16a8 (6 bytes per picture: x word, then y, width and height bytes), `font`
   the word at 1ce0 and `vga` the word at 7bdc.
   Without a label the picture numbered variant + state is copied through the mask picture (up to 0eh) or, past
   that, the setup message 16fc and the number are shown and a key awaited. With a label the button always takes
   the measured size plus 4, its focus point, is filled, framed by state (0 raised, 1 sunk, 2 flat) and gets its
   label at (x + 2, y + 2). Retail 2.10 only grows a button that is too small and centres the label. */
void w1_demo_draw_board_button(uint8_t *button, const uint8_t *table, const uint8_t *font, const uint8_t *vga)
{
    uint16_t picture = (uint16_t)(w1b_word(button, 0, 2) + w1b_word(button, 0, 4));
    uint16_t is_vga = w1b_word(vga, 0x7bdcu, 0x7bdcu) != 0;
    uint16_t label = w1b_word(button, 0, 0x14);
    uint64_t rectangle;
    int16_t width, height;

    if (label == 0) {
        const uint8_t *entry = table + (uint16_t)(picture * 6u);

        (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, w1b_word(entry, 0, 0), entry[2], entry[3], entry[4]);
        if (picture <= 0x0e) {
            W1C_CALL(w1c_draw_masked_sprite_g2)(0x3bc, &rectangle, (int16_t)w1b_word(button, 0, 8),
                                                (int16_t)w1b_word(button, 0, 10), 0x3da, (uint16_t)rectangle,
                                                (uint16_t)(rectangle >> 16));
            return;
        }
        W1C_CALL(w1c_setup_message_g2)(0, 0, 0x16fc, 0x0f, 0);
        W1C_CALL(w1c_draw_decimal_field_g5)(0, 1, picture, 5, 0x0f, 0);
        W1C_CALL(w1c_wait_for_setup_key_g2)();
        return;
    }
    W1C_CALL(w1c_set_font_g2)(w1b_word(font, 0x1ce0u, 0x1ce0u));
    W1C_CALL(w1c_measure_text_word_d3b)(label, &width, &height);
    w1b_put(button, 0, 0xc, (uint16_t)(width + 4));
    w1b_put(button, 0, 0xe, (uint16_t)(height + 4));
    w1b_put(button, 0, 0x10, (uint16_t)(((uint16_t)(w1b_word(button, 0, 0xc) - 10u) >> 1) + w1b_word(button, 0, 8)));
    w1b_put(button, 0, 0x12, (uint16_t)((w1b_word(button, 0, 0xe) >> 1) + w1b_word(button, 0, 10)));
    (void)W1C_CALL(w1c_set_active_drawing_ink_g2)(is_vga ? 3 : 7);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, w1b_word(button, 0, 8), w1b_word(button, 0, 10),
                                                w1b_word(button, 0, 0xc), w1b_word(button, 0, 0xe));
    W1C_CALL(w1c_fill_context_rectangle_g2)(&rectangle);
    switch (w1b_word(button, 0, 4)) {
    case 0:
        W1C_CALL(w1c_draw_beveled_frame_g5)(&rectangle, is_vga ? 5 : 8, is_vga ? 2 : 0x0f);
        break;
    case 1:
        W1C_CALL(w1c_draw_beveled_frame_g5)(&rectangle, is_vga ? 2 : 0x0f, is_vga ? 5 : 8);
        break;
    case 2:
        W1C_CALL(w1c_draw_beveled_frame_g5)(&rectangle, is_vga ? 2 : 8, is_vga ? 2 : 8);
        break;
    default:
        break;
    }
    W1C_CALL(w1c_set_font_g2)(w1b_word(font, 0x1ce0u, 0x1ce0u));
    (void)W1C_CALL(w1c_draw_text_word_g4)((int16_t)(w1b_word(button, 0, 8) + 2u),
                                          (int16_t)(w1b_word(button, 0, 10) + 2u), label);
}
