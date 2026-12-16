#ifndef WARLORDS1_SEG_3952_R5_H
#define WARLORDS1_SEG_3952_R5_H
#include <stdint.h>
#include "block_edition.h"

#include "block_hooks.h"

/* Original callees of the sound sequencer rebuilds (3952:xxxx, 39df:xxxx). Slots and sequences are passed
   as the original's near offsets (DGROUP words), not as C pointers. The hooks are defined in seg_3952_r5.c. */
W1C_CALLEE(void, w1c_psg_attenuation_g3, (int16_t channel, int16_t attenuation));
W1C_CALLEE(void, w1c_psg_tone_g3, (int16_t channel, uint16_t period));
W1C_CALLEE(void, w1c_psg_init_g3, (void));
W1C_CALLEE(void, w1c_speaker_gate_g3, (int16_t enabled));
W1C_CALLEE(void, w1c_pit_divisor_g3, (int16_t channel, uint16_t divisor));
W1C_CALLEE(int16_t, w1c_seq_admit_g3, (uint16_t sequence, int16_t priority, uint16_t instrument, uint16_t mode));
W1C_CALLEE(void, w1c_seq_promote_g3, (void));
W1C_CALLEE(uint16_t, w1c_seq_init_g3, (uint16_t slot, uint16_t sequence, int16_t priority, uint16_t instrument));
W1C_CALLEE(void, w1c_seq_start_g3, (uint16_t slot));
W1C_CALLEE(void, w1c_seq_silence_g3, (uint16_t slot));
W1C_CALLEE(void, w1c_seq_stop_g3, (uint16_t slot));
W1C_CALLEE(void, w1c_seq_switch_g3, (uint16_t outgoing, uint16_t incoming));
W1C_CALLEE(uint8_t, w1c_seq_command_g3, (uint16_t slot, uint16_t command));
W1C_CALLEE(void, w1c_seq_load_note_g3, (uint16_t slot));
W1C_CALLEE(int16_t, w1c_seq_next_note_g3, (uint16_t slot));
W1C_CALLEE(void, w1c_tone_output_g3, (int16_t channel, uint16_t tone));
W1C_CALLEE(int16_t, w1c_module_byte_g3, (void));

#define W1_SLOTS W1C_ADDR(0xa5d0u, 0x98eau)

static inline uint16_t w1s_get(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static inline void w1s_set(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}
#endif
