#include <stdint.h>

#include "hooks_r5g1.h"

/* The sound driver is a far entry table the program loads at run time (ds:ad78 effect dispatcher, ds:afba
   mode setter, ds:b7e4 closer); the specs pin each to original code. */

/* 12b7:022c. Driver clean-up: dispatch effect 0, then call the closer. */
void w1_shutdown_sound_driver(void)
{
    W1C_CALL(w1c_pin_effect_g1)(0);
    W1C_CALL(w1c_pin_close_g1)();
}

/* 12ab:00b4. Exit to DOS: with sound mode 4 (word at ds:0ac0), clean the driver up. */
void w1_shutdown_sound_driver_if_mode_four(const uint8_t *sound_mode)
{
    if ((uint16_t)(sound_mode[0] | ((uint16_t)sound_mode[1] << 8)) == 4) {
        w1_shutdown_sound_driver();
    }
}

/* 12b7:023c. Play sound effect `effect`: ids from 500 up use driver mode 1 (and 500 less), others mode 0; the
   mode setter is called only when the cached mode (word at ds:0ac2) changes. */
void w1_dispatch_sound_effect_with_driver_mode(int16_t effect, uint8_t *mode_cache)
{
    uint16_t cached = (uint16_t)(mode_cache[0] | ((uint16_t)mode_cache[1] << 8));

    if (effect < 500) {
        if (cached != 0) {
            mode_cache[0] = 0;
            mode_cache[1] = 0;
            W1C_CALL(w1c_pin_mode_g1)(0);
        }
    } else {
        if (cached != 1) {
            mode_cache[0] = 1;
            mode_cache[1] = 0;
            W1C_CALL(w1c_pin_mode_g1)(1);
        }
        effect = (int16_t)(effect - 500);
    }
    W1C_CALL(w1c_pin_effect_g1)(effect);
}
