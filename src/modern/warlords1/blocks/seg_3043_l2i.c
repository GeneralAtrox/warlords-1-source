#include <stdint.h>
#include <stddef.h>

#include "block_words.h"
#include "hooks_l2i.h"
#include "hooks_r10a.h"

/* Razing (segment 3043), legacy list 2i. Block form from the disassembly: the modern w1_offer_razing works on a
   W1ConstructionOrder, the original on the selection far pointer and the map. */

/* 3043:0000 offer_razing. With a selection (far pointer ds:b2e2h to the army, x and y words), the map word at the
   army's tile (segment in ds:9398h, 42h + 218 y + 2 x, `tiles` from 42h) must belong to the side in turn (bits
   7..10); its terrain class (word ds:3934h + 2 (word & 7fh)) 9 or 10 opens dialog 8 (1312:20d8, result
   returned); otherwise notice ds:750eh and the panel redraw. Returns 0 in every other case. */
int16_t w1_offer_razing_l2i(uint8_t **view, const uint8_t *tiles, const uint8_t *turn, const uint8_t *classes)
{
    const uint8_t *army = view == NULL ? NULL : *view;
    uint16_t tile;
    int16_t terrain;

    if (army == NULL) {
        return 0;
    }
    tile = w1b_word(tiles, 0, (uint16_t)(w1b_word(army, 0, 2) * 0xda + w1b_word(army, 0, 0) * 2));
    if (((tile & 0x780) >> 7) != w1b_word(turn, 0, 0)) {
        return 0;
    }
    terrain = (int16_t)w1b_word(classes, 0, (uint16_t)((tile & 0x7f) * 2));
    if (terrain == 10 || terrain == 9) {
        return W1C_CALL(w1c_offer_dialog_l2i)(8);
    }
    W1C_CALL(w1c_war_notice_r10a)(0x750e);
    W1C_CALL(w1c_redraw_panel_r10a)();
    return 0;
}
