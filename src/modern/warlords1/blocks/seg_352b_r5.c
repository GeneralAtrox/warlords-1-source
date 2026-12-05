#include <stdint.h>

#include "hooks_r5_g2.h"

/* 352b:003a. Refresh the board pointer position (17f0:01d8): the whole function is that call. */
void w1_refresh_window_input_cursor(void)
{
    W1C_CALL(w1c_update_pointer_g2)();
}
