#include <stdint.h>
#include "block_edition.h"

#include "block_io.h"
#include "block_words.h"
#include "hooks_r5_g2.h"
#include "hooks_r5g1.h"
#include "hooks_r6_g2.h"
#include "hooks_r6g1.h"

/* Block-form board and battle drawing (legacy list 2, part 3, retail 2.10), written from the disassembly: the
   modern draw code works on whole pictures, the original on the blit callbacks (ds:a6b0 copy, ds:b7d8 masked
   copy), so these make the same callback calls and the checker compares every argument. `tables` is the DGROUP
   block 3010h to 328fh (screen column words at 306eh, row words at 3080h). */

#define TABLE_BASE 0x3010u

static uint16_t tw(const uint8_t *tables, uint16_t address)
{
    return w1b_word(tables, TABLE_BASE, address);
}

/* 1a12:07a0. One army stack on the picture `sheet` at column and row of the viewport: the unit icon of `owner` and
   `type`, the flag shadow, and the strength flags (count over four adds the second flag of 16 pixels). */
void w1b_draw_army_stack(uint16_t sheet, int16_t owner, int16_t type, int16_t count, int16_t column, int16_t row,
                             const uint8_t *tables)
{
    uint16_t x = tw(tables, (uint16_t)(0x306eu + 2u * (uint16_t)column));
    uint16_t y = tw(tables, (uint16_t)(0x3080u + 2u * (uint16_t)row));
    uint16_t flag_y, index;

    W1C_CALL(w1c_pin_blit11_g1)(W1C_ARMIES, (int16_t)(type << 5), (int16_t)(owner * 0xe), 0x20, 0xe, sheet,
                                (int16_t)(x + 0xc), (int16_t)(y + 6), W1C_ARMY_MASK, (int16_t)(type << 5),
                                (int16_t)(owner * 0xe));
    W1C_CALL(w1c_pin_blit11_g1)(W1C_ARMIES, 0x20, 0x7e, 0x20, 0xe, W1C_TACTICAL, (int16_t)(x + 3), (int16_t)(y + 6), W1C_ARMY_MASK, 0x20,
                                0x7e);
    flag_y = tw(tables, (uint16_t)(0x3020u + 2u * (uint16_t)owner));
    if (count > 4) {
        W1C_CALL(w1c_pin_blit11_g1)(W1C_ARMIES, 0xa0, (int16_t)flag_y, 0x10, 5, W1C_TACTICAL, (int16_t)(x + 5), (int16_t)(y + 8),
                                    W1C_ARMY_MASK, 0xa0, (int16_t)flag_y);
        count = (int16_t)(count - 4);
    }
    if (count > 4) {
        count = 4;
    }
    index = (uint16_t)(2 * count);
    W1C_CALL(w1c_pin_blit11_g1)(W1C_ARMIES, (int16_t)tw(tables, (uint16_t)(0x3016u + index)), (int16_t)flag_y,
                                (int16_t)tw(tables, (uint16_t)(0x3032u + index)), 5, W1C_TACTICAL, (int16_t)(x + 2),
                                (int16_t)(y + 1), W1C_ARMY_MASK, (int16_t)tw(tables, (uint16_t)(0x3016u + index)),
                                (int16_t)flag_y);
}

/* 1a12:08da. The 14 item records at ds:2194 (30 bytes; the record's location byte 1 is on the ground, its tile x
   at +4 and y at +6): each one inside the viewport words (left b712, right b6f6, top ad60, bottom d1ca) and on the
   tile (x, y) (or any tile for -1) is drawn with the item sprite; returns 1. */
uint16_t w1b_draw_ground_items(int16_t x, int16_t y, const uint8_t *items, const uint8_t *left, const uint8_t *right,
                               const uint8_t *top, const uint8_t *bottom, const uint8_t *tables)
{
    int i;

    for (i = 13; i >= 0; --i) {
        const uint8_t *item = items + 30 * i;
        int16_t ix = (int16_t)w1b_word(item, 0, 4), iy = (int16_t)w1b_word(item, 0, 6);

        if (item[0] != 1) {
            continue;
        }
        if ((x == -1 || (x == ix && y == iy)) && (int16_t)w1b_word(left, 0, 0) <= ix &&
            ix <= (int16_t)w1b_word(right, 0, 0) && (int16_t)w1b_word(top, 0, 0) <= iy &&
            iy <= (int16_t)w1b_word(bottom, 0, 0)) {
            W1C_CALL(w1c_pin_blit11_g1)(
                W1C_ARMIES, 0xc0, 0xa6, 0x40, 0x14, W1C_TACTICAL,
                (int16_t)tw(tables, (uint16_t)(0x306eu + 2u * (uint16_t)(ix - (int16_t)w1b_word(left, 0, 0)))),
                (int16_t)tw(tables, (uint16_t)(0x3080u + 2u * (uint16_t)(iy - (int16_t)w1b_word(top, 0, 0)))), W1C_ARMY_MASK,
                0xc0, 0xa6);
        }
    }
    return 1;
}

/* 1a12:09a4. Every cell of the 9 by 8 viewport: the scenery cell for the map tile (map word at 42h + 0DAh * row +
   2 * column in the segment ds:92ca, masked by 7Fh; sheet position from the tables at ds:3090 and ds:318c through
   ds:303c and ds:305a) is copied (ds:a6b0) to the picture 50ah at the cell's screen position. */
uint16_t w1b_draw_viewport_terrain(const uint8_t *map, const uint8_t *left, const uint8_t *top, const uint8_t *tables)
{
    int row, column;

    for (row = 0; row < 8; ++row) {
        for (column = 0; column < 9; ++column) {
            uint16_t tile = (uint16_t)(2u * (w1b_word(map, 0, (uint16_t)(0xdau * (uint16_t)(row + (int16_t)w1b_word(top, 0, 0)) +
                                                              2u * (uint16_t)(column + (int16_t)w1b_word(left, 0, 0)) + 0x42u)) & 0x7fu));
            W1C_CALL(w1c_pin_blit8_g1)(W1C_TERRAIN, tw(tables, (uint16_t)(0x303cu + 2u * tw(tables, (uint16_t)(0x3090u + tile)))),
                                       tw(tables, (uint16_t)(0x305au + 2u * tw(tables, (uint16_t)(0x318cu + tile)))),
                                       0x28, 0x14, W1C_TACTICAL, tw(tables, (uint16_t)(0x306eu + 2u * (uint16_t)column)),
                                       tw(tables, (uint16_t)(0x3080u + 2u * (uint16_t)row)));
        }
    }
    return 1;
}
