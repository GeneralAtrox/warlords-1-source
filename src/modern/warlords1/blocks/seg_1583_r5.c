#include <stdint.h>
#include "block_edition.h"

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5g1.h"

/* Board pull-down menu highlight (segment 1583). `menu` is the block from DGROUP 9e78, as in seg_1583.c:
   [9e78] is the navigation state address (current row at +2e, shown row at +30, current heading +20, shown
   heading +22, picture +1e, row tops from +32), [9e7a] the descriptor (heading table at +0, count at +4).
   Heading records are 0x26 bytes. */

#define MENU_BASE 0x9e78u
#define MENU(address) w1b_word(menu, MENU_BASE, (uint16_t)(address))
#define MENU_PUT(address, value) w1b_put(menu, MENU_BASE, (uint16_t)(address), (uint16_t)(value))

static uint16_t invert_rectangle(uint8_t *menu_unused, uint16_t x, uint16_t y, uint16_t width, uint16_t height,
                                 uint16_t color)
{
    uint64_t rectangle = 0;

    (void)menu_unused;
    W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, x, y, width, height);
    W1C_CALL(w1c_invert_rectangle_g1)(W1C_SCREEN, (uint8_t *)&rectangle, color);
    return 0;
}

/* 1583:0b40. Move the row highlight of heading record `heading` to `row` (255 clears it): with the pointer
   hidden, invert the old row's 9-pixel strip, invert the new one, remember the row at +30. */
void w1_update_board_menu_row_highlight(int16_t heading, int16_t row, uint8_t *menu)
{
    uint16_t record = (uint16_t)((uint16_t)heading * 0x26u + MENU(MENU(0x9e7au)));
    uint16_t state = MENU(0x9e78u);

    if (MENU(state + 0x2eu) != (uint16_t)row && ((uint16_t)row != 0xffu || MENU(state + 0x30u) != 0xffu)) {
        MENU_PUT(state + 0x2eu, row);
        W1C_CALL(w1c_hide_pointer_g1)();
        if (MENU(MENU(0x9e78u) + 0x30u) != 0xffu) {
            uint16_t top = (uint16_t)(MENU(MENU(0x9e78u) + MENU(MENU(0x9e78u) + 0x30u) * 2u + 0x32u) +
                                      MENU(record + 0x10u) - 1u);

            invert_rectangle(menu, (uint16_t)(MENU(record + 0x0eu) + 1u), top, (uint16_t)(MENU(record + 0x1eu) - 3u), 9,
                             0x0f);
        }
        if (MENU(MENU(0x9e78u) + 0x2eu) != 0xffu) {
            uint16_t top = (uint16_t)(MENU(MENU(0x9e78u) + (uint16_t)row * 2u + 0x32u) + MENU(record + 0x10u) - 1u);

            invert_rectangle(menu, (uint16_t)(MENU(record + 0x0eu) + 1u), top, (uint16_t)(MENU(record + 0x1eu) - 3u), 9,
                             0x0f);
        }
        W1C_CALL(w1c_restore_pointer_g1)();
        MENU_PUT(MENU(0x9e78u) + 0x30u, row);
    }
}

/* 1583:0ea4. `bar` is the menu bar object whose word at +8 is the navigation state (stored at 9e78). Move the
   heading highlight to `heading` (255 clears it): invert the old heading's rectangle (+6, +8, +4, +c) and the
   new one, and remember the heading at +20. */
void w1_update_board_menu_heading_highlight(const uint8_t *bar, int16_t heading, uint8_t *menu)
{
    uint16_t state = (uint16_t)(bar[8] | ((uint16_t)bar[9] << 8));

    MENU_PUT(0x9e78u, state);
    if (MENU(state + 0x22u) != (uint16_t)heading && ((uint16_t)heading != 0xffu || MENU(state + 0x20u) != 0xffu)) {
        MENU_PUT(state + 0x22u, heading);
        if (MENU(state + 0x20u) != 0xffu) {
            uint16_t record = (uint16_t)(MENU(state + 0x20u) * 0x26u + MENU(MENU(0x9e7au)));

            invert_rectangle(menu, MENU(record + 6u), MENU(record + 8u), MENU(record + 4u), MENU(record + 0x0cu), 7);
        }
        if (MENU(MENU(0x9e78u) + 0x22u) != 0xffu) {
            uint16_t record = (uint16_t)(MENU(MENU(0x9e78u) + 0x22u) * 0x26u + MENU(MENU(0x9e7au)));

            invert_rectangle(menu, MENU(record + 6u), MENU(record + 8u), MENU(record + 4u), MENU(record + 0x0cu), 7);
        }
        MENU_PUT(MENU(0x9e78u) + 0x20u, heading);
    }
}

/* 1583:101e. For each heading record of the descriptor at `descriptor` (table at +0, count at +4), last to
   first: when its availability words (+12, +14) show it available and its drawn flag (+16) is clear, or the
   reverse, copy its rectangle strip with the blit (ds:a6b0) and flip the flag. `view` holds the words at ds:1aba
   (destination y) and 1abc (source y). */
#undef MENU_BASE
#define MENU_BASE W1C_ADDR(0x9e78u, 0x9334u)
void w1_sync_board_menu_heading_availability(uint16_t descriptor, uint8_t *menu, const uint8_t *view)
{
    uint16_t source_y = (uint16_t)(view[2] | ((uint16_t)view[3] << 8));
    uint16_t destination_y = (uint16_t)(view[0] | ((uint16_t)view[1] << 8));
    uint16_t left = MENU(descriptor + 4u);

    while (left != 0) {
        uint16_t record;

        left--;
        record = (uint16_t)(left * 0x26u + MENU(descriptor));
        if ((MENU(record + 0x12u) != 0 || MENU(record + 0x14u) != 0) && MENU(record + 0x16u) == 0) {
            W1C_CALL(w1c_pin_blit8_g1)((uint16_t)MENU(MENU(MENU_BASE) + 0x1eu), (int16_t)MENU(record + 6u),
                                       (int16_t)source_y, (int16_t)MENU(record + 4u), (int16_t)MENU(record + 0x0cu),
                                       W1C_SCREEN, (int16_t)MENU(record + 6u), (int16_t)destination_y);
            MENU_PUT(record + 0x16u, 1);
        }
        if ((MENU(record + 0x12u) == 0 && MENU(record + 0x14u) == 0) && MENU(record + 0x16u) != 0) {
            W1C_CALL(w1c_pin_blit8_g1)((uint16_t)MENU(MENU(MENU_BASE) + 0x1eu), (int16_t)MENU(record + 6u),
                                       (int16_t)source_y, (int16_t)MENU(record + 4u), (int16_t)MENU(record + 0x0cu),
                                       W1C_SCREEN, (int16_t)MENU(record + 6u), (int16_t)destination_y);
            MENU_PUT(record + 0x16u, 0);
        }
    }
}
