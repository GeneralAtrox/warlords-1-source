#include <stdint.h>

#include "block_words.h"
#include "hooks_r5_g2.h"
#include "hooks_r6_g2.h"
#include "hooks_group2.h"
#include "hooks_r7_g5.h"

/* 169c:004c. Draw one board button; `button` is its 0x16-byte record (variant +2, state +4, x +8, y +a,
   width +c, height +e, focus point +10 and +12, label address +14). `table` is the picture-rectangle table at
   ds:1f70 (6 bytes per picture: x word, then y, width and height bytes), `font` the word at ds:25e6, `vga` the
   word at ds:8716 and `labels` the block that starts at DGROUP offset 0 and holds the label strings (a label
   address is an offset into it).
   Without a label (+14 zero) the picture numbered variant + state is copied through the mask picture (up to 12h)
   or, past that, the setup message and the number are shown and a key awaited. With a label the button grows to
   fit it, takes its focus point, is filled, framed by state (0 raised, 1 sunk, 2 flat) and gets its label. */
void w1_draw_board_button(uint8_t *button, const uint8_t *table, const uint8_t *font, const uint8_t *vga,
                          const uint8_t *labels)
{
    uint16_t picture = (uint16_t)(w1b_word(button, 0, 2) + w1b_word(button, 0, 4));
    uint64_t rectangle = 0;
    uint16_t is_vga = w1b_word(vga, 0x8716u, 0x8716u) != 0;
    int16_t width, height;
    const uint8_t *label;

    if (w1b_word(button, 0, 0x14) == 0) {
        const uint8_t *entry = table + (uint16_t)(picture * 6u);

        W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, w1b_word(entry, 0, 0), entry[2], entry[3], entry[4]);
        if (picture <= 0x12) {
            W1C_CALL(w1c_draw_masked_sprite_g2)(0x3fc, &rectangle, (int16_t)w1b_word(button, 0, 8),
                                                (int16_t)w1b_word(button, 0, 10), 0x41a,
                                                (uint16_t)rectangle, (uint16_t)(rectangle >> 16));
            return;
        }
        W1C_CALL(w1c_setup_message_g2)(0, 0, 0x1fdc, 0x0f, 0);
        W1C_CALL(w1c_draw_decimal_field_g5)(0, 1, picture, 5, 0x0f, 0);
        W1C_CALL(w1c_wait_for_setup_key_g2)();
        return;
    }
    label = labels + w1b_word(button, 0, 0x14);
    W1C_CALL(w1c_set_font_g2)(w1b_word(font, 0x25e6u, 0x25e6u));
    W1C_CALL(w1c_measure_bitmap_text_g2)(label, &width, &height);
    if (w1b_word(button, 0, 0xc) == 0 || w1b_word(button, 0, 0xc) < (uint16_t)(width + 2)) {
        w1b_put(button, 0, 0xc, (uint16_t)(width + 4));
    }
    if (w1b_word(button, 0, 0xe) == 0 || w1b_word(button, 0, 0xe) < (uint16_t)(height + 2)) {
        w1b_put(button, 0, 0xe, (uint16_t)(height + 4));
    }
    w1b_put(button, 0, 0x10, (uint16_t)(((uint16_t)(w1b_word(button, 0, 0xc) - 10u) >> 1) + w1b_word(button, 0, 8)));
    w1b_put(button, 0, 0x12, (uint16_t)((w1b_word(button, 0, 0xe) >> 1) + w1b_word(button, 0, 10)));
    W1C_CALL(w1c_set_active_drawing_ink_g2)(is_vga ? 3 : 7);
    W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, w1b_word(button, 0, 8), w1b_word(button, 0, 10),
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
    W1C_CALL(w1c_set_font_g2)(w1b_word(font, 0x25e6u, 0x25e6u));
    (void)W1C_CALL(w1c_draw_text_g2)((int16_t)(((uint16_t)(w1b_word(button, 0, 0xc) - (uint16_t)width) >> 1) +
                                               w1b_word(button, 0, 8)),
                                     (int16_t)(((uint16_t)(w1b_word(button, 0, 0xe) - (uint16_t)height) >> 1) +
                                               w1b_word(button, 0, 10)),
                                     (uint8_t *)label);
}
