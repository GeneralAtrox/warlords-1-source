#include <stdint.h>
#include "block_edition.h"

#include "hooks_r7_g8.h"

/* Hero object list captions (segment 2e03). The three captions are texts at af06h, b262h and b28eh (formats at
   6bfeh.., 6c0ch..); the list's names and values are words from ae32h on, read one apart for the three captions
   (`list` is the block from ae32h). */

/* 2e03:01c2. Clear the three captions and, for a list of at least one object, name the current entry (word ae34h) in
   the second caption and, for two or more, the next entry (word ae36h) in the third; then draw the captions at
   (78, 10) in the board context (ad76h). */
void w1_draw_initial_hero_object_list(const uint8_t *count, const uint8_t *list, const uint8_t *context)
{
    int16_t objects = (int16_t)w1b_word(count, 0, 0);

    W1C_CALL(w1c_sprintf0_g3)(W1C_ADDR(0xaf06u, 0xa19au), W1C_ADDR(0x6bfeu, 0x6068u));
    W1C_CALL(w1c_sprintf0_g3)(W1C_ADDR(0xb262u, 0xa4f4u), W1C_ADDR(0x6c00u, 0x606au));
    W1C_CALL(w1c_sprintf0_g3)(W1C_ADDR(0xb28eu, 0xa51eu), W1C_ADDR(0x6c02u, 0x606cu));
    if (objects > 0) {
        W1C_CALL(w1c_sprintf0_g3)(W1C_ADDR(0xaf06u, 0xa19au), W1C_ADDR(0x6c04u, 0x606eu));
        W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xb262u, 0xa4f4u), W1C_ADDR(0x6c06u, 0x6070u), w1b_word(list, 0xae32u, 0xae34u));
        if (objects > 1) {
            W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xb28eu, 0xa51eu), W1C_ADDR(0x6c09u, 0x6073u), w1b_word(list, 0xae32u, 0xae36u));
        }
    }
    W1C_CALL(w1c_draw_linked_board_captions_env)(w1b_word(context, 0, 0), W1C_ADDR(0x6bc6u, 0x6030u), 0x4e, 10);
}

/* 2e03:0252. Move the selected entry (the word `index`) back (direction 0, from entry 1 on) or forward (direction 1,
   below the last entry) in a list of two or more, clear the three captions first, name the entries around it
   (previous, current, next; the next only when it is not the last) and redraw the captions with their label fields
   (width 176). Other directions, and moves that would leave the list, change nothing more than the cleared captions. */
void w1_browse_hero_object_list(int16_t direction, uint8_t *index, const uint8_t *count, const uint8_t *list,
                                const uint8_t *context)
{
    int16_t objects = (int16_t)w1b_word(count, 0, 0);
    int16_t at;

    W1C_CALL(w1c_sprintf0_g3)(W1C_ADDR(0xaf06u, 0xa19au), W1C_ADDR(0x6c0cu, 0x6076u));
    W1C_CALL(w1c_sprintf0_g3)(W1C_ADDR(0xb262u, 0xa4f4u), W1C_ADDR(0x6c0eu, 0x6078u));
    W1C_CALL(w1c_sprintf0_g3)(W1C_ADDR(0xb28eu, 0xa51eu), W1C_ADDR(0x6c10u, 0x607au));
    if (direction == 0) {
        if ((int16_t)w1b_word(index, 0, 0) < 1 || objects < 2) {
            return;
        }
        at = (int16_t)(w1b_word(index, 0, 0) - 1);
        w1b_put(index, 0, 0, (uint16_t)at);
        W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xaf06u, 0xa19au), W1C_ADDR(0x6c12u, 0x607cu), w1b_word(list, 0xae32u, (uint16_t)(0xae32u + 2 * at)));
        W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xb262u, 0xa4f4u), W1C_ADDR(0x6c15u, 0x607fu), w1b_word(list, 0xae32u, (uint16_t)(0xae34u + 2 * at)));
        W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xb28eu, 0xa51eu), W1C_ADDR(0x6c18u, 0x6082u), w1b_word(list, 0xae32u, (uint16_t)(0xae36u + 2 * at)));
    } else if (direction == 1) {
        if ((int16_t)(objects - 1) <= (int16_t)w1b_word(index, 0, 0) || objects < 2) {
            return;
        }
        at = (int16_t)(w1b_word(index, 0, 0) + 1);
        w1b_put(index, 0, 0, (uint16_t)at);
        W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xaf06u, 0xa19au), W1C_ADDR(0x6c1bu, 0x6085u), w1b_word(list, 0xae32u, (uint16_t)(0xae32u + 2 * at)));
        W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xb262u, 0xa4f4u), W1C_ADDR(0x6c1eu, 0x6088u), w1b_word(list, 0xae32u, (uint16_t)(0xae34u + 2 * at)));
        if ((int16_t)(objects - 1) != at) {
            W1C_CALL(w1c_sprintf1_g3)(W1C_ADDR(0xb28eu, 0xa51eu), W1C_ADDR(0x6c21u, 0x608bu), w1b_word(list, 0xae32u, (uint16_t)(0xae36u + 2 * at)));
        }
    } else {
        return;
    }
    W1C_CALL(w1c_draw_linked_label_fields_g3)(w1b_word(context, 0, 0), W1C_ADDR(0x6bc6u, 0x6030u), 0x4e, 10, 0xb0);
}

/* 2e03:038c. Hand the chosen list entry to the handler of the list mode (word b32c): 1 locate the magic item
   (307e:10c8), 2 reveal the site (307e:0fa2), 3 pick the item up (2cad:0734), 4 drop it (2cad:0832); mode 5 redraws
   the command panel (2d3c:00b8); other modes do nothing. */
void w1_dispatch_list_item_action(uint16_t item, const uint8_t *mode)
{
    switch (w1b_word(mode, 0, 0)) {
    case 1:
        W1C_CALL(w1c_locate_magic_item_g3)(item);
        break;
    case 2:
        W1C_CALL(w1c_reveal_site_g3)(item);
        break;
    case 3:
        W1C_CALL(w1c_pick_up_listed_item_g3)(item);
        break;
    case 4:
        W1C_CALL(w1c_drop_listed_item_g3)(item);
        break;
    case 5:
        W1C_CALL(w1c_redraw_command_panel_g3)();
        break;
    default:
        break;
    }
}
