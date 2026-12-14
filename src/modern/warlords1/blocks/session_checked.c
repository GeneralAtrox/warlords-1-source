#include <stdint.h>

#include "block_io.h"
#include "hooks_r6_g2.h"
#include "hooks_r9h.h"

/* 1260:0332: the game session that 1260:0004 enters once start-up is done. It runs the main side-turn loop
   (1312:000e) and, if that loop ever returns, leaves the game for DOS (1260:033c, a near call through
   PUSH CS). The original takes no arguments and touches no memory of its own. */
void w1_run_game_session(void)
{
    W1C_CALL(w1c_end_human_turn_r9h)();
    W1C_CALL(w1c_exit_game_to_dos_g2)();
}
