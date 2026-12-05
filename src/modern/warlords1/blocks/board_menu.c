#include <stdint.h>

#include "block_hooks.h"
#include "block_words.h"

/* Board pull-down menu and front-end shortcut lookups. */

/* 1583:0cb2. DGROUP 9e7a holds a near pointer to a word that holds the address of the heading table; each
   heading record is 0x26 bytes with a 32-bit availability mask (low word at +0x12, high word at +0x14). */
uint16_t w1_find_first_available_menu_item(int16_t heading, const uint8_t *menu)
{
    const uint16_t anchor = 0x9e7au;
    uint16_t table = w1b_word(menu, anchor, w1b_word(menu, anchor, anchor));
    uint16_t record = (uint16_t)((uint16_t)heading * 0x26u + table);

    for (uint16_t bit = 1; bit <= 30u; ++bit) {
        uint32_t mask = (uint32_t)w1b_word(menu, anchor, (uint16_t)(record + 0x12u)) |
                        ((uint32_t)w1b_word(menu, anchor, (uint16_t)(record + 0x14u)) << 16);
        if ((mask >> bit) & 1u) {
            return bit;
        }
    }
    return 255;
}

#define W1_BOARD_WORD(offset) \
    ((uint16_t)((uint16_t)board[(int32_t)(offset) - INT32_C(0x9e74)] | \
                ((uint16_t)board[(int32_t)(offset) - INT32_C(0x9e74) + 1] << 8)))

uint16_t w1_find_board_button_index(int16_t id, const uint8_t *board)
{
    uint16_t descriptor = W1_BOARD_WORD(0x9e74u);
    uint16_t count_offset = W1_BOARD_WORD((uint16_t)(descriptor + 4u));
    if (W1_BOARD_WORD(count_offset) == 0u) {
        return 0;
    }

    descriptor = W1_BOARD_WORD(0x9e74u);
    uint16_t button_offset = W1_BOARD_WORD(descriptor);
    uint16_t index = 0;
    for (;;) {
        if (W1_BOARD_WORD(button_offset) == (uint16_t)id) {
            return index;
        }
        button_offset = (uint16_t)(button_offset + 0x16u);
        ++index;

        descriptor = W1_BOARD_WORD(0x9e74u);
        count_offset = W1_BOARD_WORD((uint16_t)(descriptor + 4u));
        if (index >= W1_BOARD_WORD(count_offset)) {
            return 0;
        }
    }
}

#undef W1_BOARD_WORD

int16_t w1_decode_faction_setup_shortcut(int16_t key, const uint8_t *saved_game)
{
    if (key >= 0x13b && key <= 0x142) {
        return (int16_t)(key - 0x13b);
    }
    if (key == 0x53 || key == 0x73) {
        return 15;
    }
    if (key == 0x4c || key == 0x6c) {
        if ((saved_game[0] | saved_game[1]) != 0) {
            return 16;
        }
    }
    return -1;
}
