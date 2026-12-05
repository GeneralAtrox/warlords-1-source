#include <stdint.h>

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"

/* Board report helpers (segment 1c65). The checked stack frame each starts with (39e5:0264) has no effect. */

/* 1c65:00fa. Fill the rectangle between two corners: set_rectangle_bounds (3435:0020) for (x1, y1, x2 - x1, y2 - y1),
   then fill_context_rectangle (3435:01e6). The first argument is unused. */
void w1_fill_board_bounds(uint16_t unused, int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    uint64_t rectangle = 0;

    (void)unused;
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, (uint16_t)x1, (uint16_t)y1, (uint16_t)(x2 - x1),
                                               (uint16_t)(y2 - y1));
    W1C_CALL(w1c_fill_context_rectangle_g2)(&rectangle);
}

/* 1c65:008f. Draw a linked list of labels in the board font: select the font (word at ds:25e6, 34b7:0370), hide the
   pointer (17f0:04c6), then for each node, starting with `first` (so at least one), draw its text (node +10, a near
   address) as a label field of the given width (3587:020e) at the node's x and y (+4, +6) moved by the offsets, next
   node at +12 until it is 0; restore the pointer. `nodes` is the DGROUP block the nodes are in, anchored at
   `nodes_base`; the first argument is unused. */
void w1_draw_linked_board_label_fields(uint16_t unused, uint16_t first, int16_t dx, int16_t dy, int16_t field_width,
                                       const uint8_t *nodes, uint16_t nodes_base, const uint8_t *font_word)
{
    uint16_t node = first;

    (void)unused;
    W1C_CALL(w1c_set_font_g2)(w1b_word(font_word, 0, 0));
    W1C_CALL(w1c_hide_pointer_g2)();
    do {
        (void)W1C_CALL(w1c_draw_label_field_g2)((int16_t)(w1b_word(nodes, nodes_base, (uint16_t)(node + 4u)) + (uint16_t)dx),
                                                (int16_t)(w1b_word(nodes, nodes_base, (uint16_t)(node + 6u)) + (uint16_t)dy),
                                                w1b_word(nodes, nodes_base, (uint16_t)(node + 10u)), field_width);
        node = w1b_word(nodes, nodes_base, (uint16_t)(node + 12u));
    } while (node != 0);
    W1C_CALL(w1c_restore_pointer_g2)();
}
