#include <stdint.h>

#include "block_hooks.h"

/* Compare-DLL hooks for the original callees of the legacy list 2k checks (hooks_l2k.h). */
W1C_CALLEE_HOOK(void, w1c_world_setup_l2k, (void))
W1C_CALLEE_HOOK(void, w1c_place_ruins_l2k, (void))
