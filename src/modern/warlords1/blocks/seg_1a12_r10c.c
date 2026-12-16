#include <stdint.h>
#include "block_edition.h"

#include "hooks_r10c.h"
#include "demo_diff_orders.h"

/* Side turn start (segment 1a12), round 10 batch c. Block form from the disassembly. */

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

static void set_word(uint8_t *at, uint16_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
}

/* 1a12:007e begin_side_turn. ds:7ea6 = side, selection ds:b2e2 cleared, word 7eh of the segment in ds:92c4
   = ffffh, ds:737e = 0. Finds the city (79 down to 0, 100-byte records from ds:4632) at the side's capital
   (x, y at ds:20e4/20e6 + 20 side), -1 when none; when that record's owner byte (+19h) is not the side,
   2289:1075(side). Then 31e1:04e0(0, 999), 1a12:0000, 274c:0274, 1c8b:0004; the view around the capital
   (ds:af00 = x, af04 = y, ad60 = y - 4, b712 = x - 4, b6f6 = x + 4, d1ca = y + 3); 1a12:0214, 19d8:0038,
   the font, "%s: Click when ready!" with the side's name (ds:7eac) shown by 1312:2016, then the two
   one-time warnings (flags ds:3368/336a, options ds:2470/2472, texts ds:3310/333a), 2e41:0186, and when
   2cad:0006 returns 0 the side's flag +6 (ds:20e8) is set. Word bc14h of the segment in ds:92c6 = 999,
   31e1:0042. Returns 1. `cities` starts at ds:45e0, `sides` at ds:20e2, `focus` at ds:af00, `msgs` at
   ds:3310, `flags` at ds:3368, `options` at ds:2470. */
int16_t w1_begin_side_turn_r10c(int16_t side, uint8_t *turn, uint8_t *view, uint8_t *marker,
                                uint8_t *city_record, uint8_t *sides, const uint8_t *cities, uint8_t *focus,
                                uint8_t *top, uint8_t *left, uint8_t *right, uint8_t *bottom,
                                const uint8_t *font, const uint8_t *names, uint8_t *flags,
                                const uint8_t *options, uint8_t *msgs, uint8_t *action)
{
    uint8_t text[48] = {0};
    const uint8_t *record = sides + 2 + (uint16_t)(side * 0x14);
    uint16_t x = word_at(record);
    uint16_t y = word_at(record + 2);
#ifdef W1C_DEMO_102
    (void)cities;
#else
    int16_t city;
#endif

    set_word(turn, (uint16_t)side);
    set_word(view, 0);
    set_word(view + 2, 0);
    set_word(marker, 0xffff);
    set_word(city_record, 0);
#ifndef W1C_DEMO_102
    for (city = 0x4f; city >= 0; --city) {
        const uint8_t *at = cities + 0x52 + (uint16_t)(city * 0x64);
        if (word_at(at) == x && word_at(at + 2) == y) {
            break;
        }
    }
    if (cities[(uint16_t)(0x6b + city * 0x64)] != (uint8_t)side) {
        W1C_CALL(w1c_claim_cities_r10c)(side);
    }
#endif
    W1C_CALL(w1c_set_cursor_r10c)(0, 0x3e7);
    W1C_CALL(w1c_turn_view_r10c)();
    W1C_CALL(w1c_turn_hostility_r10c)();
    W1C_CALL(w1c_turn_groups_r10c)();
    set_word(focus, x);
    set_word(focus + 4, y);
    set_word(top, (uint16_t)(y - 4));
    set_word(left, (uint16_t)(x - 4));
    set_word(right, (uint16_t)(x + 4));
    set_word(bottom, (uint16_t)(y + 3));
    W1C_CALL(w1c_redraw_board_r10c)();
    W1C_CALL(w1c_erase_marker_r10a)();
    W1C_CALL(w1c_set_font_r10a)(word_at(font));
    W1C_CALL(w1c_sprintf_r10c)(text, W1C_ADDR(0x32fa, 0x298c), word_at(names + (uint16_t)(side * 2)));
    W1C_CALL(w1c_notice_r10c)(text);
    if (word_at(flags) == 0 && word_at(options) != 0) {
        set_word(flags, 1);
        W1C_CALL(w1c_notice_r10c)(msgs);
    }
#ifdef W1C_DEMO_102
    w1_demo_turn_notices(flags, msgs);
#else
    if (word_at(flags + 2) == 0 && word_at(options + 2) != 0) {
        set_word(flags + 2, 1);
        W1C_CALL(w1c_notice_r10c)(msgs + 0x2a);
    }
#endif
    W1C_CALL(w1c_turn_reports_r10c)();
    if (W1C_CALL(w1c_turn_check_r10c)() == 0) {
        set_word(sides + 6 + (uint16_t)(word_at(turn) * 0x14), 1);
    }
    set_word(action, 0x3e7);
    W1C_CALL(w1c_turn_done_r10c)();
    return 1;
}
