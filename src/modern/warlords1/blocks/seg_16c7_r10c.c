#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "hooks_r10c.h"

/* World state start (segment 16c7), round 10 batch c. Block form from the disassembly. */

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

static void set_word(uint8_t *at, uint16_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
}

/* 16c7:000c initialize_world_state. Counters ds:2474/2478/247a cleared, ds:b6d4 = 1, ds:acc8 = 10; the 2000
   24-byte army records of the segment in ds:92be get owner byte +5 = ffh and words +0, +2 = ffffh; the
   selection ds:b2e2 cleared; the 8 rows of 270h bytes from ds:b8e6 zeroed; ds:aa60 = 0:38f4h. For the 8
   sides (20-byte records from ds:20e2, x at +2, y at +4) the four map words around the capital (segment in
   ds:92c0, offset 2x + 218y + 42h/44h/11ch/11eh) get bits 7..10 = the side. 1b90:0026(1, 8, -1) picks a side
   whose flag +0 is set; 274c:0088 runs; 9 bytes ds:2077 go to ds:b8c6. Returns 1. */
int16_t w1_initialize_world_state_r10c(uint8_t *counters, uint8_t *ready, uint8_t *speed, uint8_t *view,
                                       uint8_t *rows, uint8_t *pointer, uint8_t *sides, uint8_t *armies,
                                       uint8_t *map, const uint8_t *source, uint8_t *copy)
{
    static const uint16_t corners[4] = {0x42, 0x11c, 0x44, 0x11e};
    int16_t index;
    uint16_t side;
    int i;

    set_word(counters, 0);
    set_word(counters + 4, 0);
    set_word(counters + 6, 0);
    set_word(ready, 1);
    set_word(speed, 0xa);
    for (index = 1999; index >= 0; --index) {
        uint8_t *army = armies + (uint16_t)(index * 0x18);
        army[5] = 0xff;
        set_word(army, 0xffff);
        set_word(army + 2, 0xffff);
    }
    set_word(view, 0);
    set_word(view + 2, 0);
    memset(rows, 0, 0x1380);
    set_word(pointer, 0);
    set_word(pointer + 2, W1C_ARMY_SEG);
    for (side = 0; side < 8; ++side) {
        const uint8_t *record = sides + 2 + side * 0x14;
        uint16_t at = (uint16_t)(word_at(record) * 2 + (int16_t)word_at(record + 2) * 0xda);
        for (i = 0; i < 4; ++i) {
            uint8_t *cell = map + (uint16_t)(at + corners[i]);
            set_word(cell, (uint16_t)((word_at(cell) & 0xf87f) | side << 7));
        }
    }
    index = W1C_CALL(w1c_pick_side_r10c)(1, 8, -1);
    set_word(sides + (uint16_t)(index * 0x14), 1);
    W1C_CALL(w1c_reset_hostility_r10c)();
    memcpy(copy, source, 9);
    return 1;
}
