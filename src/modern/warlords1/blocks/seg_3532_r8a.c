#include <stdint.h>

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r6_g3.h"

/* 3532:00fa. The shadow style of a board window (layout in seg_3552_r6.c; +0x46 and +0x48 hold the frame width
   and height). The frame context (+0x40) is pushed first and popped last. Phase 2 draws a two-pixel shadow: the
   style's ink (its own phase 8 callback, word +0x8a) is made active, then two vertical and two horizontal spans.
   Phase 4 sets the window's rectangle at +0x80 to the frame size and widens the given rectangle by two pixels (and
   returns its near offset `argument_offset`). Any other phase passes on to the style the near pointer `link`
   holds (when set) and returns its result. Phase 2, and an empty link, return an unset local in the original;
   the C returns 0 there. `window` is the window block, `link` the word block, `argument` the 8-byte rectangle. */
uint16_t w1_handle_board_window_shadow_style(uint8_t *window, uint16_t window_offset, const uint8_t *link,
                                             uint16_t phase, uint8_t *argument, uint16_t argument_offset)
{
    uint16_t result = 0;

    W1C_CALL(w1c_push_context_g3)((uint16_t)(window_offset + 0x40u));
    if (phase == 2) {
        const uint16_t ink = W1C_CALL(w1c_style_ink_g3)(window_offset, w1b_word(window, 0, 0x8a), 8, 0);
        const uint16_t width = (uint16_t)(w1b_word(window, 0, 0x46) - 2u);
        const uint16_t height = (uint16_t)(w1b_word(window, 0, 0x48) - 2u);

        (void)W1C_CALL(w1c_set_active_drawing_ink_g2)((int16_t)ink);
        W1C_CALL(w1c_draw_context_vspan_g3)((int16_t)width, 2, (int16_t)height);
        W1C_CALL(w1c_draw_context_vspan_g3)((int16_t)(w1b_word(window, 0, 0x46) - 1u), 2, (int16_t)height);
        W1C_CALL(w1c_draw_context_hspan_g3)(2, (int16_t)height, (int16_t)width);
        W1C_CALL(w1c_draw_context_hspan_g3)(2, (int16_t)(w1b_word(window, 0, 0x48) - 1u), (int16_t)width);
    } else if (phase == 4) {
        const uint16_t x = w1b_word(argument, 0, 0);
        const uint16_t y = w1b_word(argument, 0, 2);
        const uint16_t width = w1b_word(argument, 0, 4);
        const uint16_t height = w1b_word(argument, 0, 6);

        (void)W1C_CALL(w1c_set_rectangle_bounds_g2)((uint64_t *)(window + 0x80), 0, 0, width, height);
        (void)W1C_CALL(w1c_set_rectangle_bounds_g2)((uint64_t *)argument, x, y, (uint16_t)(width + 2u),
                                                    (uint16_t)(height + 2u));
        result = argument_offset;
    } else {
        const uint16_t style = w1b_word(link, 0, 0);

        if (style != 0) {
            result = W1C_CALL(w1c_style_delegate_g3)(window_offset, style, (int16_t)phase, argument);
        }
    }
    W1C_CALL(w1c_pop_context_g3)();
    return result;
}
