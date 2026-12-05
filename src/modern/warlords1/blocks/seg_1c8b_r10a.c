#include <stddef.h>
#include <stdint.h>

#include "hooks_r10a.h"

/* Group orders (segment 1c8b), round 10 batch a. Block form from the disassembly: the modern
   w1_next_group / w1_quit_group / w1_defend_group work on a whole W1PlayerOrders, these take the
   original's globals. */

/* 1c8b:0076 next_group. Clears the attack marker (1b90:0970) and the board marker (19d8:0038), then asks
   the near finder 1c8b:013e for the next group (a far pointer in DX:AX). None: the selection far pointer
   at ds:b2e2 (`view`) is cleared, a tone sounds, word 3e7h goes to the word at bc14h of the segment held in
   ds:92f4 (`action`) and the command panel is redrawn. Otherwise the group is selected (1c8b:02c0).
   Returns 1. */
int16_t w1_next_group_r10a(uint8_t *view, uint8_t *action)
{
    uint32_t group;

    W1C_CALL(w1c_clear_marker_r10a)();
    W1C_CALL(w1c_erase_marker_r10a)();
    group = W1C_CALL(w1c_find_next_group_r10a)();
    if (group == 0) {
        view[0] = view[1] = view[2] = view[3] = 0;
        W1C_CALL(w1c_tone_r10a)();
        action[0] = 0xe7;
        action[1] = 0x03;
        W1C_CALL(w1c_redraw_panel_r10a)();
    } else {
        W1C_CALL(w1c_select_group_r10a)((uint16_t)group, (uint16_t)(group >> 16));
    }
    return 1;
}

/* 1c8b:00c8 quit_group: erase the board marker, the near step 1c8b:043a, then next_group (its result). */
int16_t w1_quit_group_r10a(void)
{
    W1C_CALL(w1c_erase_marker_r10a)();
    W1C_CALL(w1c_quit_step_r10a)();
    return W1C_CALL(w1c_next_group_r10a)();
}

/* 1c8b:00d6 defend_group. No selection (far pointer at ds:b2e2 null): returns 0. Otherwise the board
   marker is erased; with no group flag (ds:377c zero) bit 0 of byte 12h of the selected army is cleared,
   else that bit of every army in the group table (eight far pointers at ds:b2ba, last first; null entries
   skipped). Then next_group, whose result is returned. Each far pointer comes as its C cell (NULL cell or
   NULL value: a null pointer). */
int16_t w1_defend_group_r10a(uint8_t **view, const uint8_t *group, uint8_t **s0, uint8_t **s1, uint8_t **s2,
                             uint8_t **s3, uint8_t **s4, uint8_t **s5, uint8_t **s6, uint8_t **s7)
{
    uint8_t **slots[8];
    int i;

    slots[0] = s0;
    slots[1] = s1;
    slots[2] = s2;
    slots[3] = s3;
    slots[4] = s4;
    slots[5] = s5;
    slots[6] = s6;
    slots[7] = s7;
    if (view == NULL || *view == NULL) {
        return 0;
    }
    W1C_CALL(w1c_erase_marker_r10a)();
    if ((group[0] | group[1]) == 0) {
        (*view)[0x12] &= 0xfe;
    } else {
        for (i = 7; i >= 0; --i) {
            if (slots[i] != NULL && *slots[i] != NULL) {
                (*slots[i])[0x12] &= 0xfe;
            }
        }
    }
    return W1C_CALL(w1c_next_group_r10a)();
}
