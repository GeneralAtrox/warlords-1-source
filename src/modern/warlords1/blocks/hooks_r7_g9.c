#include <stdint.h>

#include "block_hooks.h"

/* Compare-DLL hooks for the original callees of the round 7 batch 9 rebuilds (hooks_r7_g9.h). */
W1C_CALLEE_HOOK(uint32_t, w1c_elapsed_long_g9, (void))
