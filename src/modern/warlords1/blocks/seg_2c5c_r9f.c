#include <stdint.h>
#include "block_hooks.h"

/* Round 9 f: the deferred board action dispatcher (2c5c:000c). Its targets are full board actions (reports,
   site orders, redraws, dialogs); the spec pins each one to a logging no-op so the check proves the dispatch. */

/* 1312:20d8: open a numbered board dialog (seg_1312_r9f.c defines the hook). */
W1C_CALLEE(void, w1c_open_board_dialog_r9f, (int16_t dialog));

W1C_CALLEE_HOOK(void, w1c_board_action_3043_0000_r9f, (void))
W1C_CALLEE_HOOK(void, w1c_board_action_2c41_0002_r9f, (void))
W1C_CALLEE_HOOK(void, w1c_board_action_2e41_0002_r9f, (void))
W1C_CALLEE_HOOK(void, w1c_board_action_2c6f_0008_r9f, (void))
W1C_CALLEE_HOOK(void, w1c_board_action_2cad_06bc_r9f, (void))
W1C_CALLEE_HOOK(void, w1c_board_action_2cad_07c0_r9f, (void))
W1C_CALLEE_HOOK(void, w1c_board_action_2c5c_0134_r9f, (void))
W1C_CALLEE_HOOK(void, w1c_board_action_307e_000c_r9f, (void))
W1C_CALLEE_HOOK(void, w1c_board_action_1a12_0a42_r9f, (void))
W1C_CALLEE_HOOK(void, w1c_board_action_2b32_0812_r9f, (void))
W1C_CALLEE_HOOK(void, w1c_board_action_1a12_0b9a_r9f, (void))
W1C_CALLEE_HOOK(void, w1c_board_action_2c6f_0210_r9f, (void))
W1C_CALLEE_HOOK(void, w1c_board_action_2cad_087e_r9f, (void))
W1C_CALLEE_HOOK(void, w1c_board_action_2e41_04e8_r9f, (void))
W1C_CALLEE_HOOK(void, w1c_board_action_2e41_0372_r9f, (void))
W1C_CALLEE_HOOK(void, w1c_board_action_2e41_0594_r9f, (void))
W1C_CALLEE_HOOK(void, w1c_board_action_2e41_0418_r9f, (void))

/* 2c5c:000c: run the deferred board action in the word at ES:BC12h (ES = the segment word at DS:937Ch), through
   the original's 44-entry jump table at 2c5c:00cc, then clear the word and return 1. Actions above 43 (unsigned)
   and the table's empty entries only clear it. */
int16_t w1_dispatch_deferred_board_action_r9f(uint8_t *action)
{
    uint16_t value = (uint16_t)(action[0] | action[1] << 8);

    switch (value) {
    case 1: W1C_CALL(w1c_open_board_dialog_r9f)(0xc); break;
    case 4: W1C_CALL(w1c_open_board_dialog_r9f)(4); break;
    case 12: W1C_CALL(w1c_board_action_3043_0000_r9f)(); break;
    case 13: W1C_CALL(w1c_board_action_2c41_0002_r9f)(); break;
    case 14: W1C_CALL(w1c_board_action_2e41_0002_r9f)(); break;
    case 15: W1C_CALL(w1c_board_action_2c6f_0008_r9f)(); break;
    case 17: W1C_CALL(w1c_board_action_2cad_06bc_r9f)(); break;
    case 18: W1C_CALL(w1c_board_action_2cad_07c0_r9f)(); break;
    case 22: W1C_CALL(w1c_board_action_2c5c_0134_r9f)(); break;
    case 26: W1C_CALL(w1c_board_action_307e_000c_r9f)(); break;
    case 27: W1C_CALL(w1c_board_action_1a12_0a42_r9f)(); break;
    case 29: W1C_CALL(w1c_board_action_2b32_0812_r9f)(); break;
    case 30: W1C_CALL(w1c_board_action_1a12_0b9a_r9f)(); break;
    case 31: W1C_CALL(w1c_board_action_2c6f_0210_r9f)(); break;
    case 32: W1C_CALL(w1c_board_action_2cad_087e_r9f)(); break;
    case 34: W1C_CALL(w1c_board_action_2e41_04e8_r9f)(); break;
    case 35: W1C_CALL(w1c_board_action_2e41_0372_r9f)(); break;
    case 36: W1C_CALL(w1c_board_action_2e41_0594_r9f)(); break;
    case 37: W1C_CALL(w1c_board_action_2e41_0418_r9f)(); break;
    case 43: W1C_CALL(w1c_open_board_dialog_r9f)(0xb); break;
    default: break;
    }
    action[0] = 0;
    action[1] = 0;
    return 1;
}
