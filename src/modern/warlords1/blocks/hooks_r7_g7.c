#include <stdint.h>

#include "hooks_r7_g7.h"

W1C_CALLEE_HOOK(void, w1c_collect_window_events_g7, (void))
W1C_CALLEE_HOOK(int16_t, w1c_draw_text_word_g7, (int16_t x, int16_t y, uint16_t text))
