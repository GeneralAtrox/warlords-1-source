#ifndef WARLORDS1_HOOKS_R9E_H
#define WARLORDS1_HOOKS_R9E_H
#include <stdint.h>
#include "block_hooks.h"

/* Original callees of the round 9 batch e rebuilds (hooks_r9e.c defines them). */

/* 11a6:067c: loads dialog picture `id` (3 is HEAD) into the picture record at ds:2eeh; 0 when the load fails. */
W1C_CALLEE(int16_t, w1c_load_retail_dialog_picture_r9e, (int16_t id));
/* 1b90:0026: the dice roll the diplomacy code uses. */
W1C_CALLEE(int16_t, w1c_dice_r9e, (int16_t count, int16_t sides, int16_t bonus));
#endif
