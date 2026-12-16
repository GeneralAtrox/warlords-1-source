#include <stdint.h>
#include "block_edition.h"

#include "block_hooks.h"
#include "block_io.h"
#include "seg_3952_r5.h"

/* Sound output leaves and the channel stop/silence/start rebuilds of segments 3952 and 39df. The sequencer's
   four channel records are at DGROUP a5d0h, 28h bytes each; a record is passed to an original callee as its
   near offset. Hooks for callees that run as the original code are defined here once. */
W1C_CALLEE_HOOK(void, w1c_psg_attenuation_g3, (int16_t channel, int16_t attenuation))
W1C_CALLEE_HOOK(void, w1c_psg_tone_g3, (int16_t channel, uint16_t period))
W1C_CALLEE_HOOK(void, w1c_psg_init_g3, (void))
W1C_CALLEE_HOOK(void, w1c_speaker_gate_g3, (int16_t enabled))
W1C_CALLEE_HOOK(void, w1c_pit_divisor_g3, (int16_t channel, uint16_t divisor))
W1C_CALLEE_HOOK(int16_t, w1c_seq_admit_g3, (uint16_t sequence, int16_t priority, uint16_t instrument, uint16_t mode))
W1C_CALLEE_HOOK(void, w1c_seq_promote_g3, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_seq_init_g3, (uint16_t slot, uint16_t sequence, int16_t priority, uint16_t instrument))
W1C_CALLEE_HOOK(void, w1c_seq_start_g3, (uint16_t slot))
W1C_CALLEE_HOOK(void, w1c_seq_silence_g3, (uint16_t slot))
W1C_CALLEE_HOOK(void, w1c_seq_stop_g3, (uint16_t slot))
W1C_CALLEE_HOOK(void, w1c_seq_switch_g3, (uint16_t outgoing, uint16_t incoming))
W1C_CALLEE_HOOK(uint8_t, w1c_seq_command_g3, (uint16_t slot, uint16_t command))
W1C_CALLEE_HOOK(void, w1c_seq_load_note_g3, (uint16_t slot))
W1C_CALLEE_HOOK(int16_t, w1c_seq_next_note_g3, (uint16_t slot))
W1C_CALLEE_HOOK(void, w1c_tone_output_g3, (int16_t channel, uint16_t tone))
W1C_CALLEE_HOOK(int16_t, w1c_module_byte_g3, (void))

/* 3952:080e: PC speaker enable (port 61h bits 0 and 1), returns the byte written. */
uint8_t w1_set_pc_speaker_enabled(uint8_t enabled)
{
    uint8_t control = (uint8_t)w1_port_in(0x61u, 1);

    control = enabled == 0 ? (uint8_t)(control & 0xfcu) : (uint8_t)(control | 0x03u);
    w1_port_out(0x61u, control, 1);
    return control;
}

/* 3952:0832: PIT control word (channel in bits 6-7, mode 3, binary) to port 43h, then the divisor low byte, high
   byte to port 42h. Returns the high byte. */
uint16_t w1_program_pc_speaker_pit_divisor(uint8_t channel, uint16_t divisor)
{
    w1_port_out(0x0043u, (uint8_t)(((uint16_t)channel << 6) | 0x36u), 1);
    w1_port_out(0x0042u, (uint8_t)divisor, 1);
    w1_port_out(0x0042u, (uint16_t)(divisor >> 8), 1);
    return (uint16_t)(divisor >> 8);
}

/* 39df:000a: both speaker-control bits set up, then all four PSG channels muted through port C0h. */
uint8_t w1_initialize_programmable_sound_generator(void)
{
    uint8_t value = (uint8_t)w1_port_in(0x61u, 1);

    w1_port_out(0x61u, (uint8_t)(value & 0xefu), 1);
    value = (uint8_t)w1_port_in(0x61u, 1);
    w1_port_out(0x61u, (uint8_t)(value | 0x60u), 1);
    w1_port_out(0xc0u, 0x9fu, 1);
    w1_port_out(0xc0u, 0xbfu, 1);
    w1_port_out(0xc0u, 0xdfu, 1);
    w1_port_out(0xc0u, 0xffu, 1);
    return 0xffu;
}

/* 39df:002f: PSG tone latch (channel prefix table at DGROUP 89f4h) with the low 4 bits, then the next 6 bits. */
uint16_t w1_set_psg_tone_period(uint16_t channel, uint16_t period, const uint8_t *prefix)
{
    uint16_t high = (uint16_t)((period >> 4) & 0xff3fu);

    w1_port_out(0x00c0u, (uint8_t)(prefix[channel & 0xffu] | (period & 0x0fu)), 1);
    w1_port_out(0x00c0u, (uint8_t)high, 1);
    return high;
}

/* 39df:0050: PSG attenuation command (prefix table at DGROUP 89f9h) or'ed with the value; AX keeps the high byte
   of the channel word. */
uint16_t w1_set_psg_channel_attenuation(uint16_t channel, uint16_t attenuation, const uint8_t *prefixes)
{
    uint16_t command = (uint16_t)(((channel & 0xff00u) | prefixes[channel & 0xffu]) | attenuation);

    w1_port_out(0x00c0u, (uint8_t)command, 1);
    return command;
}

/* 3952:0000: choose the PSG or the PC speaker backend. `entry` is the far entry pointer at a670h (offset,
   segment), `backend` the two words at a6b4h. */
void w1_configure_sound_backend(const uint8_t *psg_enabled, uint8_t *entry, uint8_t *backend)
{
    if (w1s_get(psg_enabled) != 0) {
        W1C_CALL(w1c_psg_init_g3)();
        w1s_set(entry, W1C_ADDR(0x002f, 0x50fd));
        w1s_set(entry + 2, W1C_ADDR(0x29df, 0x1fac));
        w1s_set(backend, 0xb4e3);
        w1s_set(backend + 2, 1);
        return;
    }
    w1s_set(backend, 0x2870);
    w1s_set(backend + 2, 0x12);
    w1s_set(entry, W1C_ADDR(0x0832, 0x5030));
    w1s_set(entry + 2, W1C_ADDR(0x2952, 0x1fac));
}

/* 3952:07d2: mute a channel: PSG attenuation 0fh, or the speaker gate off and the PIT divisor ffffh. */
void w1_silence_sound_channel_output(const uint8_t *channel, const uint8_t *psg_enabled)
{
    if (w1s_get(psg_enabled) != 0) {
        W1C_CALL(w1c_psg_attenuation_g3)((int16_t)(int8_t)channel[8], 15);
        return;
    }
    W1C_CALL(w1c_speaker_gate_g3)(0);
    W1C_CALL(w1c_pit_divisor_g3)(2, (uint16_t)0xffffu);
}

/* 3952:0778: start a sounding note (its first byte has pitch bits 1..4). `note_window` holds the note bytes
   from DGROUP offset `note_base`. */
void w1_start_sound_channel_tone(const uint8_t *channel, const uint8_t *note_window, uint16_t note_base,
                                 const uint8_t *psg_enabled)
{
    uint16_t note = w1s_get(channel + 4);

    if ((note_window[(uint16_t)(note - note_base)] & 0x1eu) == 0) {
        return;
    }
    if (w1s_get(psg_enabled) != 0) {
        int16_t number = (int16_t)(int8_t)channel[8];

        W1C_CALL(w1c_psg_tone_g3)(number, w1s_get(channel + 0x1c));
        W1C_CALL(w1c_psg_attenuation_g3)(number, channel[0x0a]);
        return;
    }
    W1C_CALL(w1c_pit_divisor_g3)(2, w1s_get(channel + 0x1c));
    W1C_CALL(w1c_speaker_gate_g3)(1);
}

/* 3952:0366: stop a channel record `slot` (offset `slot_offset`): silence its output, clear state and priority,
   and forget it as the selected channel (word at 893eh, priority byte at 8940h). */
void w1_stop_sound_channel(uint8_t *slot, uint16_t slot_offset, uint8_t *selected, uint8_t *priority)
{
    if (slot[8] != 0) {
        W1C_CALL(w1c_seq_silence_g3)(slot_offset);
    }
    slot[2] = 0;
    slot[3] = 0;
    if (slot_offset == w1s_get(selected)) {
        w1s_set(selected, 0);
        priority[0] = 0;
    }
}

/* 3952:039a: stop every channel record whose state is nonzero. */
void w1_stop_all_sound_channels(uint8_t *slots)
{
    for (uint16_t i = 0; i < 4; ++i) {
        if (slots[i * 0x28u + 2] != 0) {
            W1C_CALL(w1c_seq_stop_g3)((uint16_t)(W1_SLOTS + i * 0x28u));
        }
    }
}

/* 3952:03c8: stop the first channel record whose sequence offset equals `key`; 1 if found. */
int16_t w1_stop_sound_channel_by_key(uint16_t key, uint8_t *slots)
{
    for (uint16_t i = 0; i < 4; ++i) {
        if (w1s_get(slots + i * 0x28u) == key) {
            W1C_CALL(w1c_seq_stop_g3)((uint16_t)(W1_SLOTS + i * 0x28u));
            return 1;
        }
    }
    return 0;
}

/* 3952:02ce: find the playing (state 2), not held (+18h clear) record with the highest priority; if it beats the
   priority byte at 8940h, switch to it from the channel word at 893eh. */
void w1_promote_higher_priority_sound_sequence(const uint8_t *priority, const uint8_t *slots,
                                               const uint8_t *selected)
{
    uint8_t highest = 0;
    uint16_t candidate = 0;

    for (uint16_t i = 0; i < 4; ++i) {
        const uint8_t *slot = slots + i * 0x28u;

        if (slot[2] == 2 && slot[0x18] == 0 && highest < slot[3]) {
            highest = slot[3];
            candidate = (uint16_t)(W1_SLOTS + i * 0x28u);
        }
    }
    if (priority[0] < highest) {
        W1C_CALL(w1c_seq_switch_g3)(w1s_get(selected), candidate);
    }
}
