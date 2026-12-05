#ifndef WARLORDS1_HOOKS_L2K_H
#define WARLORDS1_HOOKS_L2K_H
#include <stdint.h>
#include "block_hooks.h"

/* Original callees of the legacy list 2k checks (hooks_l2k.c defines them). The checks pin them to RETF, so only
   the calls are compared. */
W1C_CALLEE(void, w1c_world_setup_l2k, (void)); /* 16c7:000c, called by initialize_world_state */
W1C_CALLEE(void, w1c_place_ruins_l2k, (void)); /* 2de9:0004, called by start_new_game */
#endif
