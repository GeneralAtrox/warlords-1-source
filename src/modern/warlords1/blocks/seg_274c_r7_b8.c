#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "hooks_r7_g8.h"

/* 274c:01ea. The banner at the start of a computer faction's turn: the faction's name word (table at 7eac, indexed
   by the faction) and a short text copied from the data segment (3 bytes at 3f62h for factions 4 and 7, else 4 bytes
   at 3f65h) are formatted by the original sprintf into a local with format 3f69h; with the display flag (ds:2080)
   set, the round number (ds:b6d4) is added with format 3f77h. The text is drawn in the status line (2d3c:083a,
   original). Returns 1. `forms` is the block from 3f62h (7 bytes), `names` the table from 7eac. */
int16_t w1_show_computer_turn_banner(int16_t faction, const uint8_t *forms, const uint8_t *names,
                                     const uint8_t *show_round, const uint8_t *round)
{
    uint8_t name[10];
    uint8_t text[80];
    uint16_t entry = w1b_word(names, 0x7eacu, (uint16_t)(0x7eacu + (uint16_t)(faction * 2)));

    memset(name, 0, sizeof name);
    memset(text, 0, sizeof text);
    if (faction == 4 || faction == 7) {
        memcpy(name, forms, 3);
    } else {
        memcpy(name, forms + 3, 4);
    }
    W1C_CALL(w1c_sprintf_name_g8)(text, W1C_ADDR(0x3f69u, 0x3435u), entry, name);
    if (w1b_word(show_round, 0, 0) != 0) {
        W1C_CALL(w1c_sprintf_name_round_g8)(text, W1C_ADDR(0x3f77u, 0x3443u), entry, name, w1b_word(round, 0, 0));
    }
    (void)W1C_CALL(w1c_draw_status_message_g8)(text);
    return 1;
}
