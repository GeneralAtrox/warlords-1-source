#include <stdint.h>

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"
#include "hooks_r7_g7.h"

/* Board captions (segment 1c65). */

/* 1c65:0022. Draw a linked list of captions: select the board font (word at ds:25e6), hide the pointer, then for
   each node, starting with `first` (at least one): collect the window events, draw the node's text (+10, a near
   address) at its x and y (+4, +6) moved by the offsets; the next node is at +12 until it is 0; restore the
   pointer. `nodes` is the DGROUP block the nodes are in, anchored at `base`; the first argument is unused. */
void w1_draw_linked_board_captions(uint16_t unused, uint16_t first, int16_t dx, int16_t dy, const uint8_t *nodes,
                                   uint16_t base, const uint8_t *font_word)
{
    uint16_t node = first;

    (void)unused;
    W1C_CALL(w1c_set_font_g2)(w1b_word(font_word, 0, 0));
    W1C_CALL(w1c_hide_pointer_g2)();
    do {
        W1C_CALL(w1c_collect_window_events_g7)();
        (void)W1C_CALL(w1c_draw_text_word_g7)(
            (int16_t)(w1b_word(nodes, base, (uint16_t)(node + 4u)) + (uint16_t)dx),
            (int16_t)(w1b_word(nodes, base, (uint16_t)(node + 6u)) + (uint16_t)dy),
            w1b_word(nodes, base, (uint16_t)(node + 10u)));
        node = w1b_word(nodes, base, (uint16_t)(node + 12u));
    } while (node != 0);
    W1C_CALL(w1c_restore_pointer_g2)();
}
