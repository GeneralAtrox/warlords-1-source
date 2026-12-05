#include <stdint.h>

#include "block_hooks.h"

/* Compare-DLL hooks for the original callees of the round 9 batch e rebuilds (hooks_r9e.h). */
W1C_CALLEE_HOOK(int16_t, w1c_load_retail_dialog_picture_r9e, (int16_t id))
W1C_CALLEE_HOOK(int16_t, w1c_dice_r9e, (int16_t count, int16_t sides, int16_t bonus))
