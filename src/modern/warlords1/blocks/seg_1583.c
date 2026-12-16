#include <stdint.h>
#include "block_edition.h"

#include "block_hooks.h"
#include "block_words.h"
#include "seg_hit.h"

/* Board pull-down menu (segment 1583). `menu` is the block that starts at DGROUP 9e78: [9e78] holds the address
   of the navigation state (selection mode at +24h, stored heading at +26h, keyboard row at +28h, 32 row-top
   words from +32h) and [9e7a] the address of the menu descriptor (word 0 the heading table, +4 the heading
   count). Heading records are 0x26 bytes: id at +0, rectangle at +6..+0c, row left, top offset and width at
   +0e, +10 and +1e, availability mask at +12h/+14h, tick mask at +18h/+1ah. */

uint16_t w1_find_first_available_menu_item(int16_t heading, const uint8_t *menu);

#define MENU(address) w1b_word(menu, MENU_BASE, (uint16_t)(address))
#define MENU_PUT(address, value) w1b_put(menu, MENU_BASE, (uint16_t)(address), (uint16_t)(value))

#define MENU_BASE W1C_ADDR(0x9e78u, 0x9334u)
/* 1583:0006. Binds the menu descriptor. A descriptor whose state pointer (+8) is clear first receives the shared
   navigation state at 9e7e and its defaults. Then 9e78 takes the stored state pointer from 9e7c and 9e7a the
   descriptor. */
void w1_bind_board_menu_state(uint8_t *menu, uint8_t *descriptor)
{
    uint16_t at = (uint16_t)(MENU_BASE + (uint16_t)(descriptor - menu));

    if (MENU(at + 8u) == 0) {
        MENU_PUT(at + 8u, MENU_BASE + 0x6u);
        MENU_PUT(MENU_BASE + 0x4u, MENU_BASE + 0x6u);
        MENU_PUT(MENU_BASE + 0x26u, 0xffu);
        MENU_PUT(MENU_BASE + 0x28u, 0xffu);
        MENU_PUT(MENU_BASE + 0x2cu, 0);
        MENU_PUT(MENU_BASE + 0x2eu, 1);
        MENU_PUT(MENU_BASE + 0x30u, W1C_ADDR(6, 5));
        MENU_PUT(MENU_BASE + 0x32u, 1);
        MENU_PUT(MENU_BASE + 0x24u, W1C_ADDR(900, 836));
    }
    MENU_PUT(MENU_BASE, MENU(MENU_BASE + 0x4u));
    MENU_PUT(MENU_BASE + 0x2u, at);
}

#undef MENU_BASE
#define MENU_BASE 0x9e78u
/* 1583:0ad0. Row (30 down to 0) of the open menu, under heading record `heading`, whose rectangle holds the
   pointer: left [+0e], top = the row's top word + [+10], width [+1e], height 9. 0xff when none. */
uint16_t w1_find_board_menu_row(int16_t heading, const uint8_t *menu, const uint8_t *pointer)
{
    uint16_t record = (uint16_t)((uint16_t)heading * 0x26u + MENU(MENU(0x9e7au)));
    for (uint16_t row = 31; row != 0;) {
        --row;
        int16_t y = (int16_t)(uint16_t)(MENU(MENU(0x9e78u) + 0x32u + 2u * row) + MENU(record + 0x10u));
        if (w1b_pointer_in_rectangle(pointer, (int16_t)MENU(record + 0x0eu), y, (int16_t)MENU(record + 0x1eu), 9)) {
            return row;
        }
    }
    return 0xffu;
}

/* 1583:0c32. The stored heading while the navigation mode is 2; otherwise the id of the last heading (reverse
   table order) whose rectangle holds the pointer; 0xff when none. */
uint16_t w1_find_board_menu_heading(const uint8_t *menu, const uint8_t *pointer)
{
    if (MENU(MENU(0x9e78u) + 0x24u) == 2u) {
        return MENU(MENU(0x9e78u) + 0x26u);
    }
    for (uint16_t count = MENU(MENU(0x9e7au) + 4u); count != 0;) {
        --count;
        uint16_t record = (uint16_t)(count * 0x26u + MENU(MENU(0x9e7au)));
        if (w1b_pointer_in_rectangle(pointer, (int16_t)MENU(record + 6u), (int16_t)MENU(record + 8u),
                                     (int16_t)MENU(record + 10u), (int16_t)MENU(record + 12u))) {
            return MENU(record);
        }
    }
    return 0xffu;
}

/* 1583:0d04. Keeps the keyboard row (the navigation state's word at +28h) when it is the no-row sentinel 0xff or
   its availability bit is set (the 32-bit mask shifted right by the row's low byte); otherwise the first
   available item of the heading. */
uint16_t w1_resolve_keyboard_menu_row(int16_t heading, const uint8_t *menu)
{
    uint16_t row = MENU(MENU(0x9e78u) + 0x28u);
    if (row != 0xffu) {
        uint16_t record = (uint16_t)((uint16_t)heading * 0x26u + MENU(MENU(0x9e7au)));
        uint32_t mask = (uint32_t)MENU(record + 0x12u) | ((uint32_t)MENU(record + 0x14u) << 16);
        uint16_t shift = row & 0xffu;
        if ((shift >= 32u ? 0u : (mask >> shift) & 1u) == 0) {
            return w1_find_first_available_menu_item(heading, menu + 2);
        }
    }
    return row;
}

/* 1583:0d5c and 0e00. Find the last heading (reverse table order) with this id in the table at `headings` and
   set or clear one row's bit in a 32-bit mask at +18h (tick) or +12h (availability). The bit is a 16-bit shift
   of 1 by row & 31: rows 16..31 therefore change nothing, and the high word becomes FFFFh only for row 15 (the
   sign of a 16-bit value). Row 0 instead fills the low word with all ones or zeros and clears the high word. */
static void set_mask_bit(const uint8_t *menu, uint8_t *headings, uint16_t mask_offset, int16_t heading_id,
                         int16_t row, int16_t value)
{
    uint16_t count = w1b_word(menu, 0, 4);
    if (count == 0) {
        return;
    }
    uint16_t bit = (uint16_t)(1u << ((uint16_t)row & 31u) & 0xffffu);
    do {
        --count;
        uint8_t *heading = headings + (uint16_t)(count * 0x26u);
        if (w1b_word(heading, 0, 0) == (uint16_t)heading_id) {
            uint16_t low, high = 0;
            if (row == 0) {
                low = value != 0 ? 0xffffu : 0;
            } else {
                low = (uint16_t)(w1b_word(heading, 0, mask_offset) & (uint16_t)~bit);
                if (value != 0) {
                    low |= bit;
                    high = (uint16_t)((int16_t)bit < 0 ? 0xffffu : 0);
                }
            }
            w1b_put(heading, 0, mask_offset, low);
            w1b_put(heading, 0, (uint16_t)(mask_offset + 2u), high);
            return;
        }
    } while (count != 0);
}

void w1_set_board_menu_tick(const uint8_t *menu, int16_t heading_id, int16_t row, int16_t value, uint8_t *headings)
{
    set_mask_bit(menu, headings, 0x18u, heading_id, row, value);
}

void w1_set_board_menu_row_availability(const uint8_t *menu, int16_t heading_id, int16_t row, int16_t value,
                                        uint8_t *headings)
{
    set_mask_bit(menu, headings, 0x12u, heading_id, row, value);
}

/* 1583:0f6c, called by the board menu key dispatcher; does nothing. */
void w1_board_menu_unmatched_key_hook(void)
{
}

/* 1583:10ca, the human board idle branch's hook; does nothing. */
void w1_board_menu_idle_hook(void)
{
}
