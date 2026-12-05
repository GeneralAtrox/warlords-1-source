#include <stdint.h>

#include "block_words.h"
#include "hooks_r6_g3.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g5.h"

/* 16e8:082e. Wait for a setup key: poll (16e8:089a, original) until it reports one. */
void w1_wait_for_setup_key(void)
{
    while (W1C_CALL(w1c_poll_setup_key_g5)() == 0) {
    }
}

/* 16e8:083e. Wait for a window event of the kind mask 00aah (filter 0) into a local record (3457:0040). */
void w1_wait_for_window_event_mask_aa(void)
{
    uint8_t event[16];

    W1C_CALL(w1c_wait_for_window_event_g5)(0xaa, 0, event);
}

/* 16e8:0858. Drain the keyboard: while a key is waiting (39e5:23a2) read it (39e5:23b6); Escape sets the
   cancel word at ds:08c6, Ctrl+F (6) flips the flag byte at ds:08c8 and sounds the feedback tone. `cancel` is
   the word at 08c6, `flag` the byte at 08c8. */
void w1_poll_computer_turn_keys(uint8_t *cancel, uint8_t *flag)
{
    while (W1C_CALL(w1c_key_ready_g3)() != 0) {
        uint16_t key = W1C_CALL(w1c_key_read_g3)();

        if (key == 0x1b) {
            w1b_put(cancel, 0x08c6u, 0x08c6u, 1);
        } else if (key == 6) {
            *flag ^= 1;
            W1C_CALL(w1c_play_feedback_tone_g1)();
        }
    }
}
