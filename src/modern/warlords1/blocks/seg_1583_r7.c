#include <stdint.h>
#include "block_edition.h"

#include "hooks_r5_g2.h"
#include "hooks_r5g1.h"
#include "hooks_r6_g2.h"
#include "hooks_r6g1.h"
#include "hooks_group2.h"
#include "hooks_r7_g5.h"
#include "menu_r7.h"

/* Board pull-down menu drawing (segment 1583); the blocks are those of menu_r7.h. */

/* 1583:0526. Switch the open menu to heading record `heading`: forget the shown row and heading (+30, +2e = ff),
   hide the pointer, put the old pull-down's background back, store the heading (+26), move the heading highlight
   (the descriptor is the menu bar) and draw the new pull-down, then show the pointer. */
void w1_switch_board_menu_heading(int16_t heading, MENU_BLOCKS)
{
    MENU_OF(m);

    MP(MSTATE + 0x30u, 0xff);
    MP(MSTATE + 0x2eu, 0xff);
    W1C_CALL(w1c_hide_pointer_g2)();
    W1C_CALL(w1c_restore_pull_down_background_g5)(MW(MSTATE + 0x26u), 0);
    MP(MSTATE + 0x26u, heading);
    W1C_CALL(w1c_update_menu_heading_highlight_g5)(MDESC, (uint16_t)heading);
    W1C_CALL(w1c_draw_pull_down_g5)(MW(MSTATE + 0x26u));
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1583:04e2. Follow the pointer in the open menu: when it is over another heading (not ff), switch to it; then the
   row under the pointer is stored as the keyboard row (+28) and highlighted. */
void w1_refresh_board_menu_pointer_selection(MENU_BLOCKS)
{
    MENU_OF(m);
    uint16_t heading = W1C_CALL(w1c_find_menu_heading_g5)();
    uint16_t row;

    if (heading != 0xff && MW(MSTATE + 0x26u) != heading) {
        W1C_CALL(w1c_switch_menu_heading_g5)(heading);
    }
    row = W1C_CALL(w1c_find_menu_row_g5)(MW(MSTATE + 0x26u));
    MP(MSTATE + 0x28u, row);
    W1C_CALL(w1c_update_menu_row_highlight_g5)(MW(MSTATE + 0x26u), row);
}

/* 1583:0902. Save what heading record `heading` will cover into the state's picture (the picture is allocated at
   the record's size; 0 when that fails) and draw the pull-down's frame: a body fill (colour 1 on VGA, 0fh on EGA),
   two spans along the bottom and two along each side. `vga` is the word at ds:8716. */
uint16_t w1_save_and_draw_board_pull_down_background(int16_t heading, MENU_BLOCKS, const uint8_t *vga)
{
    MENU_OF(m);
    uint16_t record = (uint16_t)((uint16_t)heading * 0x26u + MW(MDESC));
    uint64_t rectangle = 0;
    int16_t width, height, bottom, across, right;

    if (W1C_CALL(w1c_allocate_planar_picture_g1)(w1m_at(&m, (uint16_t)MSTATE), (int16_t)MW(record + 0x1eu),
                                                 MW(record + 0x20u)) == 0) {
        return 0;
    }
    W1C_CALL(w1c_pin_blit8_g1)(W1C_SCREEN, (int16_t)MW(record + 0x0eu), (int16_t)MW(record + 0x10u),
                               (int16_t)MW(record + 0x1eu), (int16_t)MW(record + 0x20u), (uint16_t)MSTATE, 0, 0);
    height = (int16_t)(MW(record + 0x20u) - 2);
    W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, MW(record + 0x0eu) + 1u, MW(record + 0x10u),
                                          (uint16_t)(MW(record + 0x1eu) - 3u), (uint16_t)height);
    W1C_CALL(w1c_fill_picture_rectangle_g2)(W1C_SCREEN, &rectangle, w1b_word(vga, 0x8716u, 0x8716u) == 0 ? 0x0f : 1);
    bottom = (int16_t)(MW(record + 0x10u) + MW(record + 0x20u));
    width = (int16_t)(MW(record + 0x1eu) - 2);
    W1C_CALL(w1c_hspan_g2)(W1C_SCREEN, MW(record + 0x0eu), (uint16_t)(bottom - 2), (uint16_t)width, 0);
    W1C_CALL(w1c_hspan_g2)(W1C_SCREEN, (uint16_t)(MW(record + 0x0eu) + 2), (uint16_t)(bottom - 1), (uint16_t)width, 0);
    W1C_CALL(w1c_vspan_g2)(W1C_SCREEN, MW(record + 0x0eu), MW(record + 0x10u), (uint16_t)height, 0);
    right = (int16_t)(MW(record + 0x0eu) + MW(record + 0x1eu));
    across = (int16_t)(MW(record + 0x20u) - 1);
    W1C_CALL(w1c_vspan_g2)(W1C_SCREEN, (uint16_t)(right - 2), MW(record + 0x10u), (uint16_t)across, 0);
    W1C_CALL(w1c_vspan_g2)(W1C_SCREEN, (uint16_t)(right - 1), (uint16_t)(MW(record + 0x10u) + 1u), (uint16_t)across, 0);
    return 1;
}

/* The low bit of the 32-bit mask (low word, high word) after `count` single-bit right shifts, count a byte. */
static uint16_t mask_bit(uint16_t low, uint16_t high, uint8_t count)
{
    for (; count != 0; --count) {
        uint16_t carry = (uint16_t)(high & 1u);

        high = (uint16_t)(high >> 1);
        low = (uint16_t)((low >> 1) | (uint16_t)(carry << 15));
    }
    return (uint16_t)(low & 1u);
}

/* 1583:057c. Lay out and draw the pull-down of heading record `heading`. The record's text list (+1c) is a list of
   text addresses ended by a null one: a text starting with '%' is a separator line, one followed by a '&' text has
   a second column; texts take rows in order, each item numbered from 1, and every item's row top goes into the state's
   row-top words (+32, ff for an unavailable one: the availability mask +12 shifted right by the item number). The
   first pass measures (width +1e, height +20, second column +22), the second draws the saved background and the
   texts: availability picks the font (ds:25de unavailable, 25dc available), a tick mask (+18) puts the tick string at
   1ab8h before the text. `strip` is the word at ds:1a94 (the menu-bar strip is saved on first use), `fonts` the
   words from ds:25d8, `dref` the word at ds:8916 and `display` the descriptor it points at (at 8846h here),
   `vga` the word at 8716h. */
void w1_layout_and_draw_board_pull_down(int16_t heading, MENU_BLOCKS, uint8_t *strip, const uint8_t *fonts,
                                        const uint8_t *dref, const uint8_t *display, const uint8_t *vga)
{
    MENU_OF(m);
    uint16_t record = (uint16_t)((uint16_t)heading * 0x26u + MW(MDESC));
    uint16_t list = MW(record + 0x1cu);
    uint16_t index = 0, number = 1, widest = 0;
    int16_t width, height, second_height;
    uint16_t high_word;

#define TEXT_ADDRESS(i) MW(list + 2u * (uint16_t)(i))
#define TEXT_FIRST(i) (*w1m_at(&m, TEXT_ADDRESS(i)))
    if (w1b_word(strip, 0x1a94u, 0x1a94u) == 0) {
        uint16_t span = w1b_word(display, 0x8846u, (uint16_t)(w1b_word(dref, 0x8916u, 0x8916u) + 4u));

        W1C_CALL(w1c_pin_blit8_g1)(W1C_SCREEN, 0, 0, (int16_t)span, 10, W1C_ADDR(0x1a96, 0x128e), 0, 0);
        W1C_CALL(w1c_pin_blit8_g1)(W1C_ARMIES, 0, 0xbe, (int16_t)span, 10, W1C_SCREEN, 0, 0);
        w1b_put(strip, 0x1a94u, 0x1a94u, 1);
    }
    for (uint16_t k = 31; k != 0; --k) {
        MP(MSTATE + (uint16_t)(k - 1u) * 2u + 0x32u, 0xff);
    }
    W1C_CALL(w1c_set_font_g2)(w1b_word(fonts, 0x25d8u, 0x25d8u));
    MP(MSTATE + 0x26u, heading);
    MP(record + 0x22u, 0);
    MP(record + 0x1eu, 0);
    MP(record + 0x20u, 2);
    if (TEXT_FIRST(index) != 0) {
        do {
            uint16_t row_height;

            if (TEXT_FIRST(index) == '%') {
                ++index;
                row_height = 0;
            } else {
                uint16_t indent = ((uint16_t)(MW(record + 0x1au) + (uint16_t)(MW(record + 0x18u) > 0xfffcu)) == 0 &&
                                   MW(record + 0x18u) == 0xfffdu) ? 0 : 7;
                uint16_t first = index++, edge;

                MP(MSTATE + 0x32u + 2u * number,
                   mask_bit(MW(record + 0x12u), MW(record + 0x14u), (uint8_t)number) == 0 ? 0xffu : MW(record + 0x20u));
                ++number;
                W1C_CALL(w1c_measure_bitmap_text_g2)(w1m_at(&m, TEXT_ADDRESS(first)), &width, &height);
                second_height = height;
                indent = (uint16_t)(indent + (uint16_t)width);
                row_height = (uint16_t)height;
                if (MW(record + 0x22u) < (uint16_t)(indent + 5u)) {
                    MP(record + 0x22u, indent + 5u);
                }
                if (TEXT_FIRST(index) == '&') {
                    edge = (uint16_t)(indent + 5u);
                    if (MW(record + 0x22u) < edge) {
                        MP(record + 0x22u, edge);
                    } else {
                        edge = MW(record + 0x22u);
                    }
                    index = (uint16_t)(index + 2u);
                    W1C_CALL(w1c_measure_bitmap_text_g2)(w1m_at(&m, TEXT_ADDRESS(first + 2u)), &width, &height);
                    if ((int16_t)widest < width) {
                        widest = (uint16_t)width;
                    }
                    indent = (uint16_t)(edge + widest);
                    if (second_height < height) {
                        row_height = (uint16_t)height;
                    }
                }
                if (MW(record + 0x1eu) < (uint16_t)(indent + 3u)) {
                    MP(record + 0x1eu, indent + 3u);
                }
            }
            MP(record + 0x20u, MW(record + 0x20u) + row_height + 2u);
        } while (TEXT_FIRST(index) != 0);
    }
    MP(record + 0x20u, MW(record + 0x20u) + 1u);
    if (w1_save_and_draw_board_pull_down_background(heading, ptrs, nav, desc, table, actions, text, nul, vga) == 0) {
        return;
    }
    if (TEXT_FIRST(0) != 0) {
        uint16_t row = 2, at = 0, next;

        number = 1;
        do {
            if (TEXT_FIRST(at) == '%') {
                next = (uint16_t)(at + 1u);
                W1C_CALL(w1c_hspan_g2)(W1C_SCREEN, MW(record + 0x0eu) + 1u, (uint16_t)(MW(record + 0x10u) + row - 1u),
                                       (uint16_t)(MW(record + 0x1eu) - 2u), 0);
                row = (uint16_t)(row + 2u);
            } else {
                uint16_t x = 3;

                W1C_CALL(w1c_set_font_g2)(w1b_word(fonts, 0x25d8u, mask_bit(MW(record + 0x12u), MW(record + 0x14u),
                                                                           (uint8_t)number) == 0 ? 0x25deu : 0x25dcu));
                high_word = MW(record + 0x1au);
                if (MW(record + 0x18u) != 0 || high_word != 0) {
                    if (mask_bit(MW(record + 0x18u), high_word, (uint8_t)number) != 0) {
                        (void)W1C_CALL(w1c_draw_text_g2)((int16_t)(MW(record + 0x0eu) + x),
                                                         (int16_t)(MW(record + 0x10u) + row), w1m_at(&m, 0x1ab8u));
                    }
                    x = (uint16_t)(x + 7u);
                }
                ++number;
                next = (uint16_t)(at + 1u);
                (void)W1C_CALL(w1c_draw_text_g2)((int16_t)(MW(record + 0x0eu) + x), (int16_t)(MW(record + 0x10u) + row),
                                                 w1m_at(&m, TEXT_ADDRESS(at)));
                if (TEXT_FIRST(next) == '&') {
                    next = (uint16_t)(at + 3u);
                    (void)W1C_CALL(w1c_draw_text_g2)((int16_t)(MW(record + 0x0eu) + MW(record + 0x22u)),
                                                     (int16_t)(MW(record + 0x10u) + row),
                                                     w1m_at(&m, TEXT_ADDRESS(at + 2u)));
                }
                row = (uint16_t)(row + 10u);
            }
            at = next;
        } while (TEXT_FIRST(at) != 0);
    }
#undef TEXT_ADDRESS
#undef TEXT_FIRST
}
