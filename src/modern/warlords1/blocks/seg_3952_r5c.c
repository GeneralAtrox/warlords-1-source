#include <stdint.h>

#include "block_hooks.h"
#include "seg_3952_r5.h"

/* 3952:046e. One tick of a channel record's tone: apply the pitch slide (+1eh, accelerating by +20h) and the
   vibrato (+22h, amplitude +24h within +26h) to the tone (+1ch), send the new tone through the output routine
   whose near pointer is the word at a670h (called as the original) when this record is the selected one, trim the
   PSG attenuation near the end of the note from the word table at 89eeh, and when the note's duration (+1ah)
   runs out silence the output, step to the next note and restart the tone. */
void w1_tick_tone_sequence(uint8_t *slots, uint16_t slot_offset, const uint8_t *selected, const uint8_t *psg_enabled,
                           const uint8_t *attenuation_table)
{
    uint8_t *slot = slots + (uint16_t)(slot_offset - W1_SLOTS);
    int16_t channel = (int16_t)(int8_t)slot[8];
    uint16_t duration;

    if (w1s_get(slot + 0x1e) != 0) {
        uint16_t step = w1s_get(slot + 0x20);

        w1s_set(slot + 0x1c, (uint16_t)(w1s_get(slot + 0x1c) + w1s_get(slot + 0x1e)));
        w1s_set(slot + 0x1e, (uint16_t)(w1s_get(slot + 0x1e) + step));
        if (w1s_get(slot + 0x1e) == 0) {
            w1s_set(slot + 0x1e, (uint16_t)(w1s_get(slot + 0x1e) + step));
        }
        if (w1s_get(selected) == slot_offset) {
            W1C_CALL(w1c_tone_output_g3)(channel, w1s_get(slot + 0x1c));
        }
    }
    if (w1s_get(slot + 0x22) != 0) {
        int16_t level;

        w1s_set(slot + 0x24, (uint16_t)(w1s_get(slot + 0x24) + w1s_get(slot + 0x22)));
        level = (int16_t)w1s_get(slot + 0x24);
        if (level < 0) {
            level = (int16_t)(0 - level);
        }
        if ((int16_t)w1s_get(slot + 0x26) < level) {
            w1s_set(slot + 0x22, (uint16_t)(0 - w1s_get(slot + 0x22)));
        }
        if (w1s_get(selected) == slot_offset) {
            W1C_CALL(w1c_tone_output_g3)(channel, (uint16_t)(w1s_get(slot + 0x24) + w1s_get(slot + 0x1c)));
        }
    }
    duration = w1s_get(slot + 0x1a);
    if (w1s_get(psg_enabled) != 0 && duration < 2 && slot[0x0b] == 0) {
        W1C_CALL(w1c_psg_attenuation_g3)(channel,
            (int16_t)(w1s_get(attenuation_table + duration * 2u) + slot[0x0a]));
    }
    w1s_set(slot + 0x1a, (uint16_t)(duration - 1u));
    if (duration == 0) {
        if (slot[8] != 0) {
            W1C_CALL(w1c_seq_silence_g3)(slot_offset);
        }
        if ((uint8_t)W1C_CALL(w1c_seq_next_note_g3)(slot_offset) != 0 && slot[8] != 0) {
            W1C_CALL(w1c_seq_start_g3)(slot_offset);
        }
    }
}
