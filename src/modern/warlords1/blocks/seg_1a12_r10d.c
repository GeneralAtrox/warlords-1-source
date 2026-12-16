#include <stdint.h>
#include "block_edition.h"

#include "hooks_r10d.h"

/* Board markers and army cells (segment 1a12), round 10 batch d. Block form from the disassembly. */

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

static void set_word(uint8_t *at, uint16_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
}

/* 1a12:02d0 draw_tool_marker. The focus square (ds:af00 x, ds:af04 y) relative to the view's left/top
   (ds:b712/ad60) picks the pixel position from the column and row tables (ds:306e + 8, ds:3080 + 5). When
   tool 2 or tool 1bh is off (1312:1ab4 returns 0) the marker is masked-blitted from source row 84h and the
   state word (bc2eh of the segment in ds:92c8) is 7. Otherwise the focus tile (word 42h + 2 x + dah y of the
   map segment in ds:92ca): a city (bit 800h) of the turn's side (bits 780h, ds:7ea6) blits row 70h and sets
   3, anything else row 98h and 5. Every blit goes through the masked blit pointer ds:b7d8. */
void w1_draw_tool_marker_r10d(const uint8_t *focus, const uint8_t *left, const uint8_t *top,
                              const uint8_t *columns, const uint8_t *rows, const uint8_t *side,
                              const uint8_t *map, uint8_t *state)
{
    int16_t x = (int16_t)word_at(focus);
    int16_t y = (int16_t)word_at(focus + 4);
    int16_t px = (int16_t)(word_at(columns + (uint16_t)(2 * (x - (int16_t)word_at(left)))) + 8);
    int16_t py = (int16_t)(word_at(rows + (uint16_t)(2 * (y - (int16_t)word_at(top)))) + 5);
    uint16_t tile;
    int16_t source_y;

    if (W1C_CALL(w1c_tool_state_r10d)(2) == 0 || W1C_CALL(w1c_tool_state_r10d)(0x1b) == 0) {
        W1C_CALL(w1c_pin_blit11_g1)(W1C_ARMIES, 0x118, 0x84, 0x30, 0x14, W1C_SCREEN, px, py, W1C_ARMY_MASK, 0x118, 0x84);
        set_word(state, 7);
        return;
    }
    tile = word_at(map + (uint16_t)(0xda * y + 2 * x + 0x42));
    source_y = ((tile & 0x800) != 0 && ((tile & 0x780) >> 7) == word_at(side)) ? 0x70 : 0x98;
    W1C_CALL(w1c_pin_blit11_g1)(W1C_ARMIES, 0x118, source_y, 0x30, 0x14, W1C_SCREEN, px, py, W1C_ARMY_MASK, 0x118, source_y);
    set_word(state, source_y == 0x70 ? 3 : 5);
}

/* 1a12:0536 draw_visible_armies. A 9 x 8 grid of the view (column-major, 8 rows a column) starts with type
   2 and count 0 per square. Each army (count ds:acc8, 24-byte records at the segment in ds:92c2; x, y, type
   byte 4) that is live (x not -1, byte 5 not ffh) and inside the view (ds:b712..b6f6, ds:ad60..d1ca), and at
   (x, y) when x is not -1, counts in its square; the square's type becomes the army's when its priority
   (signed bytes at ds:32ea) is higher, except the selected army (far pointer ds:b2e2 equal to the record in
   segment 38f4h as the checker loads it, the immediate in the code) when the group flag ds:377c is 0, whose type is written last. Then each square with armies,
   columns 8..0 and rows 7..0, is drawn by 1a12:07a0(50ah, terrain, type, count, column, row), terrain being
   bits 780h of the map word. Returns 1. */
int16_t w1_draw_visible_armies_r10d(int16_t x, int16_t y, const uint8_t *count, const uint8_t *armies,
                                    const uint8_t *priority, const uint8_t *top, const uint8_t *bottom,
                                    const uint8_t *left, const uint8_t *right, const uint8_t *view,
                                    const uint8_t *group, const uint8_t *map)
{
    int8_t type[72];
    int8_t many[72];
    int16_t army;
    int16_t column;
    int16_t row;
    int16_t selected = 0;

    for (column = 0; column < 72; ++column) {
        type[column] = 2;
        many[column] = 0;
    }
    for (army = (int16_t)word_at(count) - 1; army != -1; --army) {
        const uint8_t *record = armies + (uint16_t)(army * 0x18);
        int16_t ax = (int16_t)word_at(record);
        int16_t ay = (int16_t)word_at(record + 2);
        int16_t cell;

        if (ax == -1 || record[5] == 0xff) {
            continue;
        }
        if (ay < (int16_t)word_at(top) || ay > (int16_t)word_at(bottom) || ax < (int16_t)word_at(left) ||
            ax > (int16_t)word_at(right)) {
            continue;
        }
        if (x != -1 && (ax != x || ay != y)) {
            continue;
        }
        cell = (int16_t)((ax - (int16_t)word_at(left)) * 8 + ay - (int16_t)word_at(top));
        ++many[cell];
        if (word_at(view) == (uint16_t)(army * 0x18) && word_at(view + 2) == W1C_ARMY_SEG && word_at(group) == 0) {
            selected = 1;
            continue;
        }
        if ((int8_t)priority[(int8_t)type[cell]] < (int8_t)priority[(int8_t)record[4]]) {
            type[cell] = (int8_t)record[4];
        }
    }
    if (selected) {
        const uint8_t *record = armies + word_at(view);
        type[(uint16_t)(((int16_t)word_at(record) - (int16_t)word_at(left)) * 8 + (int16_t)word_at(record + 2) -
                        (int16_t)word_at(top))] = (int8_t)record[4];
    }
    for (column = 8; column >= 0; --column) {
        for (row = 7; row >= 0; --row) {
            int16_t cell = (int16_t)(column * 8 + row);
            uint16_t at;

            if (many[cell] == 0) {
                continue;
            }
            at = (uint16_t)(((int16_t)word_at(top) + row) * 0xda + (column + (int16_t)word_at(left)) * 2 + 0x42);
            W1C_CALL(w1c_draw_army_cell_r10d)(W1C_TACTICAL, (int16_t)((word_at(map + at) & 0x780) >> 7), type[cell],
                                              many[cell], column, row);
        }
    }
    return 1;
}
