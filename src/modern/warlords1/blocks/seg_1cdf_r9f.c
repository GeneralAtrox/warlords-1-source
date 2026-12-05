#include <stdint.h>
#include "block_hooks.h"
#include "block_io.h"

/* Round 9 f: keypad army orders (1cdf:08fc). Callees: 1b90:00b6 the city at a map cell (near record address or
   0), 1cdf:0000 move the selection to a cell, 2289:0004 attack facing a direction (0..7 clockwise from north). */
W1C_CALLEE_HOOK(uint16_t, w1c_city_at_1b90_00b6_r9f, (int16_t x, int16_t y))
W1C_CALLEE_HOOK(void, w1c_move_selection_1cdf_0000_r9f, (int16_t x, int16_t y))
W1C_CALLEE_HOOK(void, w1c_attack_facing_2289_0004_r9f, (int16_t facing))

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

/* The map word of cell (x, y): rows of 0DAh bytes from offset 42h of the map segment (word DS:92F6h). */
static uint16_t map_cell(const uint8_t *map, int16_t x, int16_t y)
{
    return word_at(map + (uint16_t)(0x42 + (uint16_t)(0xda * y) + 2 * x));
}

/* 1cdf:08fc: keypad digit '1'..'9' (not '5') steps from the focus cell (far pointer DS:B2E2h: x, y) to its
   neighbour (jump table 1cdf:09f6). A city there that is not the current player's (byte +19h vs DS:7EA6h) and
   whose own cell's terrain kind (map word & 7Fh into the word table DS:3934h) is 10, or an empty cell holding an
   army (bit 800h) of another owner (bits 780h), is attacked facing that way; else the selection moves there.
   Returns 1, or 0 for any other key. */
int16_t w1_dispatch_keypad_army_order_r9f(int16_t key, const uint8_t *focus, const uint8_t *player,
                                          const uint8_t *kinds, const uint8_t *map)
{
    static const int8_t dx[9] = {-1, 0, 1, -1, 0, 1, -1, 0, 1};
    static const int8_t dy[9] = {1, 1, 1, 0, 0, 0, -1, -1, -1};
    static const int8_t facing[9] = {5, 4, 3, 6, 0, 2, 7, 0, 1};
    uint16_t index = (uint16_t)(key - 0x31), city, cell;
    int16_t x, y;
    int attack = 0;

    if (index > 8 || index == 4)
        return 0;
    x = (int16_t)(word_at(focus) + dx[index]);
    y = (int16_t)(word_at(focus + 2) + dy[index]);
    city = W1C_CALL(w1c_city_at_1b90_00b6_r9f)(x, y);
    if (city != 0) {
        const uint8_t *record = w1_near_pointer(city);
        if (record[0x19] != player[0]) {
            cell = map_cell(map, (int16_t)word_at(record), (int16_t)word_at(record + 2));
            attack = word_at(kinds + 2 * (cell & 0x7f)) == 0xa;
        }
    } else {
        cell = map_cell(map, x, y);
        attack = (cell & 0x800) && ((cell & 0x780) >> 7) != word_at(player);
    }
    if (attack)
        W1C_CALL(w1c_attack_facing_2289_0004_r9f)(facing[index]);
    else
        W1C_CALL(w1c_move_selection_1cdf_0000_r9f)(x, y);
    return 1;
}
