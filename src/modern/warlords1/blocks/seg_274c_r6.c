#include <stdint.h>

#include "block_words.h"
#include "hooks_r6_g3.h"

/* Computer turn start (segment 274c), round 6 group 3. */

/* 274c:0318. The strategy callback for the computer city production pass: runs 277d:0010 and returns 1. */
int16_t w1_run_computer_city_production(void)
{
    W1C_CALL(w1c_advance_city_production_g3)();
    return 1;
}
