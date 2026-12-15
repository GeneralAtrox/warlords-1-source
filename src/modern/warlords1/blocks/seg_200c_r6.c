#include <stdint.h>

#include "hooks_r6_g2.h"

/* Retail options window (segment 200c): the Observe, Enhance and Intense Combat controls. A side's flag words
   are the original's; the button variant is 0eh when the option is on and 10h when off. */

static uint16_t word_of(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

/* 200c:2520. Toggle Observe (the low byte of the side's word at ds:208e + 2 * side) unless `selected_side` is
   -1, then for sides 8 down to 1 refresh button 42h + side: enabled when the side is active (ds:2322) and not
   of type 1 (ds:7e86), variant 0eh when enabled and its Observe word is nonzero, else 10h. */
void w1_toggle_retail_side_observe(int16_t selected_side, uint8_t *flags, const uint8_t *active,
                                   const uint8_t *side_type)
{
    if (selected_side != -1) {
        flags[(uint16_t)(2u * (uint16_t)selected_side)] ^= 1u;
    }
    for (uint16_t side = 8; side != 0; --side) {
        const uint16_t offset = (uint16_t)(2u * (side - 1u));
        const int enabled = word_of(active + offset) != 0 && word_of(side_type + offset) != 1u;
        const int on = enabled && word_of(flags + offset) != 0;

        W1C_CALL(w1c_button_variant_g2)((int16_t)(side + 0x42u), on ? 0x0e : 0x10);
        W1C_CALL(w1c_button_state_g2)((int16_t)(side + 0x42u), (int16_t)enabled);
    }
}

/* 200c:271c. Toggle Enhance (the low byte of the side's word at ds:209e + 2 * side) unless `selected_side` is
   -1, then refresh button 53h + side for sides 8 down to 1: enabled when the side is active, variant 0eh when
   enabled and its Enhance word is nonzero, else 10h. */
void w1_toggle_retail_side_enhancement(int16_t selected_side, uint8_t *flags, const uint8_t *active)
{
    if (selected_side != -1) {
        flags[(uint16_t)(2u * (uint16_t)selected_side)] ^= 1u;
    }
    for (uint16_t side = 8; side != 0; --side) {
        const uint16_t offset = (uint16_t)(2u * (side - 1u));
        const int enabled = word_of(active + offset) != 0;
        const int on = enabled && word_of(flags + offset) != 0;

        W1C_CALL(w1c_button_variant_g2)((int16_t)(side + 0x53u), on ? 0x0e : 0x10);
        W1C_CALL(w1c_button_state_g2)((int16_t)(side + 0x53u), (int16_t)enabled);
    }
}

/* 200c:2796. Toggle the Intense Combat setting (low byte of the word at ds:2088) unless `action` is -1, then
   refresh button 53h: variant 10h when the setting word is zero, else 0eh, state 1. */
void w1_toggle_retail_intense_combat(int16_t action, uint8_t *setting)
{
    if (action != -1) {
        setting[0] ^= 1u;
    }
    W1C_CALL(w1c_button_variant_g2)(0x53, word_of(setting) == 0 ? 0x10 : 0x0e);
    W1C_CALL(w1c_button_state_g2)(0x53, 1);
}
