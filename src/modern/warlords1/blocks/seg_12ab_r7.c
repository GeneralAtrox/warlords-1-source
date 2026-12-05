#include <stdint.h>

#include "block_words.h"
#include "hooks_r7_g4.h"

/* Sound effect dispatch (segment 12ab), round 7 group 4. */

/* 12ab:0048. The sound mode (ds:0ac0) 0 plays the effect as a sample (1fac:00f8). Mode 4 sends the driver command 53h
   for effect 0 or 52h for effects 1 to 4 (12b7:023c), through the function's frame word at ds:dfe6 (one word
   argument): any other effect sends that word as it was, unset, then polls the driver (12b7:01fc) until a voice is
   busy and again until all are idle. Other modes do nothing. `mode` is the word at ds:0ac0 and `local` the frame word. */
void w1_dispatch_retail_sound_effect(int16_t effect, const uint8_t *mode, uint8_t *local)
{
    uint16_t sound_mode = w1b_word(mode, 0x0ac0u, 0x0ac0u);

    if (sound_mode == 0) {
        W1C_CALL(w1c_play_sampled_effect_g4)(effect);
        return;
    }
    if (sound_mode != 4) {
        return;
    }
    if (effect == 0) {
        w1b_put(local, 0xdfe6u, 0xdfe6u, 0x53);
    } else if (effect > 0 && effect < 5) {
        w1b_put(local, 0xdfe6u, 0xdfe6u, 0x52);
    }
    W1C_CALL(w1c_send_sound_command_g4)((int16_t)w1b_word(local, 0xdfe6u, 0xdfe6u));
    while (W1C_CALL(w1c_poll_sound_voices_g4)() == 0) {
    }
    while (W1C_CALL(w1c_poll_sound_voices_g4)() != 0) {
    }
}
