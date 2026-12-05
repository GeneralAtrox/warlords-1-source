#include <stdint.h>

#include "block_hooks.h"
#include "block_words.h"
#include "seg_3952_r5.h"

/* Round 8 (agent a): the sound timer tick. The four channel records are at DGROUP a5d0h, 28h bytes each. */
W1C_CALLEE_HOOK(void, w1c_playback_handler0_r8a, (uint16_t channel))
W1C_CALLEE_HOOK(void, w1c_playback_handler1_r8a, (uint16_t channel))
W1C_CALLEE_HOOK(void, w1c_playback_handler2_r8a, (uint16_t channel))
W1C_CALLEE(void, w1c_playback_handler0_r8a, (uint16_t channel));
W1C_CALLEE(void, w1c_playback_handler1_r8a, (uint16_t channel));
W1C_CALLEE(void, w1c_playback_handler2_r8a, (uint16_t channel));

/* 3952:0404. Each channel that is playing (state byte +2 equal to 2) and not held (+0x18 zero) runs the playback
   handler its kind selects: the word at the near pointer in +6 is the index into the far pointer table at 89deh
   (four bytes each). Afterwards the channel with the highest priority byte (+3, first of equals, read after its
   handler ran) takes over from the channel in the word at 893eh when it beats the byte at 8940h (the sequencer
   switch 3952:0738). `kinds` is the block from 9000h that holds the indexes, `selected` the word at 893eh and
   `priority` the byte at 8940h. */
void w1_tick_sound_channels(const uint8_t *slots, const uint8_t *kinds, const uint8_t *selected,
                            const uint8_t *priority)
{
    uint8_t highest = 0;
    uint16_t candidate = 0;

    for (uint16_t i = 0; i < 4; ++i) {
        const uint8_t *slot = slots + i * 0x28u;
        const uint16_t offset = (uint16_t)(W1_SLOTS + i * 0x28u);

        if (slot[2] == 2 && slot[0x18] == 0) {
            switch (w1b_word(kinds, 0x9000u, w1s_get(slot + 6))) {
            case 0:
                W1C_CALL(w1c_playback_handler0_r8a)(offset);
                break;
            case 1:
                W1C_CALL(w1c_playback_handler1_r8a)(offset);
                break;
            default:
                W1C_CALL(w1c_playback_handler2_r8a)(offset);
                break;
            }
            if (highest < slot[3]) {
                highest = slot[3];
                candidate = offset;
            }
        }
    }
    if (priority[0] < highest) {
        W1C_CALL(w1c_seq_switch_g3)(w1s_get(selected), candidate);
    }
}
