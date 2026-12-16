#include <stdint.h>
#include "block_edition.h"

#include "hooks_r10a.h"

/* Board messages and hero item dialogs (segments 29b2, 2cad), round 10 batch a. Block form from the
   disassembly: the modern versions draw into a W1Picture or only build the object list. */

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

/* 29b2:0a6a show_timed_map_message. A non-null `text` (near offset) is measured (3587:02e0 into two
   locals), drawn in the font held at ds:25e6 after the caption strip is cleared (2d3c:0000), centred on
   x = 320 at y = 178 (3587:0138); then the timed wait 1c65:01bf(`wait`) runs, even for null text. */
void w1_show_timed_map_message_r10a(uint16_t text, int16_t wait, const uint8_t *font)
{
    int16_t width = 0;
    int16_t height = 0;

    if (text != 0) {
        W1C_CALL(w1c_measure_text_r10a)(text, &width, &height);
        W1C_CALL(w1c_set_font_r10a)(word_at(font));
        W1C_CALL(w1c_clear_caption_r10a)();
        W1C_CALL(w1c_draw_text_r10a)((int16_t)(0x140 - width / 2), 0xb2, text);
    }
    W1C_CALL(w1c_wait_message_r10a)(wait);
}

/* The body of 2cad:07c0 and 2cad:087e: with no selection (far pointer ds:b2e2) or no hero (far pointer
   ds:b2b6) the notice `refusal` is shown and the command panel redrawn: 0. Otherwise the item dialog
   2e03:0000(2, 0, 0, hero) opens, status `status` is shown, the dialog mode ds:b32c becomes `mode` and board
   dialog 5 opens: 1. The pointers are only tested and passed on, so their raw words come in. */
static int16_t open_item_dialog(const uint8_t *view, const uint8_t *hero, uint8_t *dialog_mode, uint16_t refusal,
                                uint16_t status, uint16_t mode)
{
    if ((word_at(view) | word_at(view + 2)) == 0 || (word_at(hero) | word_at(hero + 2)) == 0) {
        W1C_CALL(w1c_war_notice_r10a)(refusal);
        W1C_CALL(w1c_redraw_panel_r10a)();
        return 0;
    }
    W1C_CALL(w1c_open_item_dialog_r10a)(2, 0, 0, word_at(hero), word_at(hero + 2));
    W1C_CALL(w1c_status_word_r10a)(status);
    dialog_mode[0] = (uint8_t)mode;
    dialog_mode[1] = 0;
    W1C_CALL(w1c_open_dialog_r10a)(5);
    return 1;
}

/* 2cad:07c0: notice 6685h, status 66abh, mode 4. */
int16_t w1_hero_item_dialog_07c0_r10a(const uint8_t *view, const uint8_t *hero, uint8_t *dialog_mode)
{
    return open_item_dialog(view, hero, dialog_mode, W1C_ADDR(0x6685, 0x5aef), W1C_ADDR(0x66ab, 0x5b15), 4);
}

/* 2cad:087e: notice 66c0h, status 66e3h, mode 5. */
int16_t w1_hero_item_dialog_087e_r10a(const uint8_t *view, const uint8_t *hero, uint8_t *dialog_mode)
{
    return open_item_dialog(view, hero, dialog_mode, W1C_ADDR(0x66c0, 0x5b2a), W1C_ADDR(0x66e3, 0x5b4d), 5);
}
