#include <stdint.h>

#include "block_hooks.h"
#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"
#include "hooks_r6_g3.h"

/* Demo 1.02 board-window definition procedures (wdefs) with no Retail C. A wdef takes the window, the near
   link word, a message and its argument. Window layout as in the shadow style (seg_3532_r8a.c): +0x00 the
   client drawing context, +0x40 the frame context, +0x46 and +0x48 the frame width and height, +0x80 the
   client rectangle, +0x8a the near style whose far callback (+2) gives the inks. */

/* Retail 3435 rectangle helpers (blocks/seg_3435.c, seg_3435_r5.c); Demo 1fb6:d816, d84e, d980, d9dc. */
uint16_t w1_set_rectangle_bounds(uint8_t *rectangle, uint16_t rectangle_offset, uint16_t x, uint16_t y,
                                 uint16_t width, uint16_t height);
uint16_t w1_inset_rectangle(uint8_t *rectangle, uint16_t rectangle_offset, int16_t horizontal, int16_t vertical);
void w1_outline_context_rectangle(const uint8_t *rectangle);
void w1_fill_context_rectangle(const uint8_t *rectangle);

/* The diagnostic printf to standard output (Demo 1fb6:e796): format string, then one word. */
W1C_CALLEE_HOOK(void, w1c_demo_report_diagnostic, (uint16_t format, uint16_t value))

/* The far callback of the style the link word names: window, style, message, argument. */
W1C_CALLEE_HOOK(uint16_t, w1c_demo_window_delegate, (uint16_t window, uint16_t style, uint16_t message,
                                                     uint16_t argument))

static uint16_t w1_demo_style_ink(const uint8_t *window, uint16_t window_offset, int16_t message)
{
    return W1C_CALL(w1c_style_ink_g3)(window_offset, w1b_word(window, 0, 0x8a), message, 0);
}

/* Message 4 of both wdefs: the client rectangle (+0x80) gets the argument's size at 0, 0, then the argument
   rectangle is set to its own origin moved by `grow` and its size grown by three times `grow` (both read
   after the first store). Returns the argument's near offset. */
static uint16_t w1_demo_size_window(uint8_t *window, uint16_t window_offset, uint8_t *argument,
                                    uint16_t argument_offset, uint16_t grow)
{
    (void)w1_set_rectangle_bounds(window + 0x80, (uint16_t)(window_offset + 0x80u), 0, 0,
                                  w1b_word(argument, 0, 4), w1b_word(argument, 0, 6));
    (void)w1_set_rectangle_bounds(argument, argument_offset, (uint16_t)(w1b_word(argument, 0, 0) - grow),
                                  (uint16_t)(w1b_word(argument, 0, 2) - grow),
                                  (uint16_t)(w1b_word(argument, 0, 4) + 3u * grow),
                                  (uint16_t)(w1b_word(argument, 0, 6) + 3u * grow));
    return argument_offset;
}

/* Demo 1fb6:e7ca (246 bytes; Retail 3532:0004 has the same instructions and no C). The plain wdef. With the
   frame context pushed: message 3 pushes the client context, sets the style's message-7 ink and fills the
   client rectangle; message 4 sizes the client rectangle (see above, no growth); messages 6, 7 and 8 return
   7, 0Fh and 0; a message above 8 prints "Unimplemented wdef opcode: %d" (DGROUP 7b38h). Messages 0, 1, 2,
   3, 5 and above 8 return an unset local in the original; the C returns 0. */
uint16_t w1_demo_handle_plain_board_window(uint8_t *window, uint16_t window_offset, uint16_t message,
                                           uint8_t *argument, uint16_t argument_offset)
{
    uint16_t result = 0;

    W1C_CALL(w1c_push_context_g3)((uint16_t)(window_offset + 0x40u));
    switch (message) {
    case 3:
        W1C_CALL(w1c_push_context_g3)(window_offset);
        (void)W1C_CALL(w1c_set_active_drawing_ink_g2)((int16_t)w1_demo_style_ink(window, window_offset, 7));
        w1_fill_context_rectangle(window + 0x80);
        W1C_CALL(w1c_pop_context_g3)();
        break;
    case 4:
        result = w1_demo_size_window(window, window_offset, argument, argument_offset, 0);
        break;
    case 6:
        result = 7;
        break;
    case 7:
        result = 0xf;
        break;
    case 8:
        result = 0;
        break;
    case 0:
    case 1:
    case 2:
    case 5:
        break;
    default:
        W1C_CALL(w1c_demo_report_diagnostic)(0x7b38, message);
        break;
    }
    W1C_CALL(w1c_pop_context_g3)();
    return result;
}

/* Demo 1fb6:f0f8 (468 bytes; Retail 3587:03e2 has the same instructions and no C). The framed wdef. With the
   frame context pushed: message 2 outlines the frame (style message-6 ink, rectangle 0, 0, width - 2,
   height - 2), draws the top and left inner edges one pixel in (message-8 ink), then the right and bottom
   inner shadow lines (message-7 ink), and passes the message to the style the link word names with the link
   itself as the style argument. Message 4 sizes the client rectangle and grows the argument by 2 each side
   (6 in size). Messages 6 and 7 return 0Fh and 7. Any other message goes to the style the link word names
   (when set) and returns its result; an empty link word returns an unset local in the original (0 here). */
uint16_t w1_demo_handle_framed_board_window(uint8_t *window, uint16_t window_offset, const uint8_t *link,
                                            uint16_t link_offset, uint16_t message, uint8_t *argument,
                                            uint16_t argument_offset)
{
    uint16_t result = 0;

    W1C_CALL(w1c_push_context_g3)((uint16_t)(window_offset + 0x40u));
    if (message == 2) {
        uint8_t frame[8];
        const uint16_t width = w1b_word(window, 0, 0x46);
        const uint16_t height = w1b_word(window, 0, 0x48);

        (void)W1C_CALL(w1c_set_active_drawing_ink_g2)((int16_t)w1_demo_style_ink(window, window_offset, 6));
        (void)w1_set_rectangle_bounds(frame, 0, 0, 0, (uint16_t)(width - 2u), (uint16_t)(height - 2u));
        w1_outline_context_rectangle(frame);
        (void)W1C_CALL(w1c_set_active_drawing_ink_g2)((int16_t)w1_demo_style_ink(window, window_offset, 8));
        (void)w1_inset_rectangle(frame, 0, 1, 1);
        W1C_CALL(w1c_context_hspan_g2)(w1b_word(frame, 0, 0), w1b_word(frame, 0, 2), w1b_word(frame, 0, 4));
        W1C_CALL(w1c_context_vspan_g2)(w1b_word(frame, 0, 0), w1b_word(frame, 0, 2), w1b_word(frame, 0, 6));
        (void)W1C_CALL(w1c_set_active_drawing_ink_g2)((int16_t)w1_demo_style_ink(window, window_offset, 7));
        W1C_CALL(w1c_context_vspan_g2)((uint16_t)(w1b_word(window, 0, 0x46) - 4u), 2,
                                       (uint16_t)(w1b_word(window, 0, 0x48) - 5u));
        W1C_CALL(w1c_context_hspan_g2)(2, (uint16_t)(w1b_word(window, 0, 0x48) - 4u),
                                       (uint16_t)(w1b_word(window, 0, 0x46) - 5u));
        result = W1C_CALL(w1c_demo_window_delegate)(window_offset, link_offset, message, argument_offset);
    } else if (message == 4) {
        result = w1_demo_size_window(window, window_offset, argument, argument_offset, 2);
    } else if (message == 6) {
        result = 0xf;
    } else if (message == 7) {
        result = 7;
    } else {
        const uint16_t style = w1b_word(link, 0, 0);

        if (style != 0) {
            result = W1C_CALL(w1c_demo_window_delegate)(window_offset, style, message, argument_offset);
        }
    }
    W1C_CALL(w1c_pop_context_g3)();
    return result;
}

W1C_CALLEE_HOOK(uint16_t, w1c_demo_td_position_dialog, (uint16_t x, uint16_t width, uint16_t height))
W1C_CALLEE_HOOK(uint16_t, w1c_demo_td_create_window, (uint16_t flags, uint16_t position, uint16_t title,
                                                      uint16_t style, uint16_t extra))
W1C_CALLEE_HOOK(void, w1c_demo_td_set_font, (uint16_t font))
W1C_CALLEE_HOOK(void, w1c_demo_td_draw_glyph, (uint16_t x, uint16_t y, uint16_t glyph))
W1C_CALLEE_HOOK(void, w1c_demo_td_draw_text, (uint16_t x, uint16_t y, uint16_t format, ...))
W1C_CALLEE_HOOK(void, w1c_demo_td_draw_beveled_frame, (const uint8_t *rectangle, uint16_t light, uint16_t dark))
W1C_CALLEE_HOOK(uint16_t, w1c_demo_td_wait_for_event, (uint32_t mask, uint8_t *unused_event))
W1C_CALLEE_HOOK(void, w1c_demo_td_destroy_window, (uint16_t window))

/* Demo 1000:76e2 (238 bytes). A developer test dialog no Demo code calls: a 150 by 60 board window placed by
   the dialog positioner (title "" at DGROUP 2090h, style word 7bbah) whose handle goes to DGROUP a922h; glyph
   45h at 0, 0 in font [1cd2h], "Hello %d %ss" (2098h) with 5 and "Button" (2091h) at 41h, 34h in font
   [1cdah]; two 40 by 8 bevelled frames at (2, 10) with colours 0, 15 and at (2, 25) with 15, 0; then it
   waits for an event of mask 0AAh and destroys the window. `style` is the word at 7bbah, `fonts` the words
   at 1cd2h and 1cdah, `dialog` the word at a922h. */
void w1_demo_show_button_test_dialog(const uint8_t *style, const uint8_t *fonts, uint8_t *dialog)
{
    uint8_t frame[8];
    uint8_t event[16];
    const uint16_t position = W1C_CALL(w1c_demo_td_position_dialog)(0, 0x96, 0x3c);

    w1b_put(dialog, 0, 0, W1C_CALL(w1c_demo_td_create_window)(0, position, 0x2090, w1b_word(style, 0, 0), 0));
    W1C_CALL(w1c_demo_td_set_font)(w1b_word(fonts, 0, 0));
    W1C_CALL(w1c_demo_td_draw_glyph)(0, 0, 0x45);
    W1C_CALL(w1c_demo_td_set_font)(w1b_word(fonts, 0, 8));
    W1C_CALL(w1c_demo_td_draw_text)(0x41, 0x34, 0x2098, 5, 0x2091);
    (void)w1_set_rectangle_bounds(frame, 0, 2, 0xa, 0x28, 8);
    W1C_CALL(w1c_demo_td_draw_beveled_frame)(frame, 0, 0xf);
    (void)w1_set_rectangle_bounds(frame, 0, 2, 0x19, 0x28, 8);
    W1C_CALL(w1c_demo_td_draw_beveled_frame)(frame, 0xf, 0);
    (void)W1C_CALL(w1c_demo_td_wait_for_event)(0xaa, event);
    W1C_CALL(w1c_demo_td_destroy_window)(w1b_word(dialog, 0, 0));
}
