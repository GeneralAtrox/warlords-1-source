#include <stdint.h>

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"
#include "hooks_r5g1.h"
#include "hooks_r7_g7.h"

/* Tactical board (segment 1a12), round 7. */

W1C_CALLEE(uint16_t, w1c_read_bios_ticks_g2, (int16_t mode, uint8_t *ticks));

static int32_t read_ticks(int32_t *high_low)
{
    uint8_t ticks[4];

    (void)W1C_CALL(w1c_read_bios_ticks_g2)(0, ticks);
    *high_low = (int32_t)((uint32_t)ticks[0] | ((uint32_t)ticks[1] << 8) | ((uint32_t)ticks[2] << 16) |
                          ((uint32_t)ticks[3] << 24));
    return *high_low;
}

/* 1a12:0bc0. Hide the pointer; when the tile (x, y) is strictly inside the viewport's eight by seven border (view
   origin words ds:b712 and ds:ad60), draw the 120 by 60 effect through the mask blit at ds:b7d8 at the screen
   position the tables ds:306c (by column) and ds:307e (by row) give, plus (8, 5). With sound off (word ds:208c zero)
   wait about 20 BIOS ticks (the low words' difference taken as a signed 16-bit value, or the 32-bit clock reaching
   the deadline), else dispatch sound effect 0. Restore the pointer. `tables` is the block from ds:306c. */
void w1_show_battle_map_effect(int16_t x, int16_t y, const uint8_t *view_x, const uint8_t *view_y,
                               const uint8_t *tables, const uint8_t *sound)
{
    const int16_t left = (int16_t)w1b_word(view_x, 0, 0);
    const int16_t top = (int16_t)w1b_word(view_y, 0, 0);

    W1C_CALL(w1c_hide_pointer_g2)();
    if (left < x && x < (int16_t)(left + 8) && top < y && y < (int16_t)(top + 7)) {
        const int16_t screen_x = (int16_t)w1b_word(tables, 0x306cu, (uint16_t)(0x306cu + 2u * (uint16_t)(x - left)));
        const int16_t screen_y = (int16_t)w1b_word(tables, 0x306cu, (uint16_t)(0x307eu + 2u * (uint16_t)(y - top)));

        W1C_CALL(w1c_pin_blit11_g1)(0x3fc, 0x208, 0, 0x78, 0x3c, 0x880e, (int16_t)(screen_x + 8),
                                    (int16_t)(screen_y + 5), 0x41a, 0x208, 0);
    }
    if (w1b_word(sound, 0, 0) == 0) {
        int32_t now;
        uint32_t start;
        uint16_t deadline_low;
        int16_t deadline_high;
        int16_t now_high;
        uint16_t now_low;

        read_ticks(&now);
        now_low = (uint16_t)now;
        now_high = (int16_t)(now >> 16);
        start = (uint32_t)now;
        deadline_low = (uint16_t)(now_low + 0x14u);
        deadline_high = (int16_t)(now_high + (0xffebu < now_low ? 1 : 0));
        (void)start;
        for (;;) {
            const uint16_t difference = (uint16_t)(deadline_low - now_low);
            const int16_t sign = (int16_t)difference >> 15;

            if (deadline_high < now_high || (deadline_high <= now_high && deadline_low <= now_low) ||
                0x14 < (int16_t)(((int16_t)difference ^ sign) - sign)) {
                break;
            }
            read_ticks(&now);
            now_low = (uint16_t)now;
            now_high = (int16_t)(now >> 16);
        }
    } else {
        W1C_CALL(w1c_dispatch_sound_g7)(0);
    }
    W1C_CALL(w1c_restore_pointer_g2)();
}
