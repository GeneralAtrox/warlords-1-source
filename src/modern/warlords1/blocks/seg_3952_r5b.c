#include <stdint.h>

#include "block_hooks.h"
#include "seg_3952_r5.h"

/* Sound sequencer rebuilds of segment 3952 that call other original sequencer routines. A channel record is
   28h bytes at DGROUP a5d0h + 28h*n (`slots` is that block from a5d0h); the sequence data a record's
   cursor (+4) walks is the block `seq`, whose first byte is the original's DGROUP offset SEQ_BASE. The mode
   word a record's +6 points to is in the block `modes` from MODE_BASE. */
#define SEQ_BASE 0xc000u
#define MODE_BASE 0x9000u
#define INSTRUMENT_BASE 0xd000u


static uint8_t *slot_of(uint8_t *slots, uint16_t offset)
{
    return slots + (uint16_t)(offset - W1_SLOTS);
}

/* 3952:0738: hand the output channel from `outgoing` (0 for none) to `incoming`; `selected` is the word at 893eh,
   `priority` the byte at 8940h. */
void w1_switch_sound_output_channel(uint8_t *slots, uint16_t outgoing, uint16_t incoming, const uint8_t *modes,
                                    uint8_t *selected, uint8_t *priority)
{
    uint8_t *in = slot_of(slots, incoming);
    uint16_t mode_address;

    if (outgoing != 0) {
        W1C_CALL(w1c_seq_silence_g3)(outgoing);
        slot_of(slots, outgoing)[8] = 0;
    }
    in[8] = 2;
    w1s_set(selected, incoming);
    priority[0] = in[3];
    mode_address = w1s_get(in + 6);
    if (w1s_get(modes + (uint16_t)(mode_address - MODE_BASE)) != 1) {
        W1C_CALL(w1c_seq_start_g3)(incoming);
    }
}

/* 3952:06b0: execute one sequence command word on a record. Operation (bits 1..4): 0 ends the sequence (resuming
   the saved record if any, then stopping this one) and returns 0; 1 moves the cursor by the operand, forward
   when bits 5..7 are clear, else back; 4 loads the record's +6 from the table at 8bcch. Returns 1 otherwise. */
uint16_t w1_execute_sound_sequence_command(uint8_t *slots, uint16_t slot_offset, uint16_t command,
                                           const uint8_t *table)
{
    uint8_t *slot = slot_of(slots, slot_offset);
    uint16_t operation = (uint16_t)((command >> 1) & 15u);
    uint16_t operand = (uint16_t)(command >> 8);

    if (operation == 0) {
        if (w1s_get(slot + 0x16) != 0) {
            slot_of(slots, w1s_get(slot + 0x16))[0x18] = 0;
            W1C_CALL(w1c_seq_switch_g3)(slot_offset, w1s_get(slot + 0x16));
        }
        W1C_CALL(w1c_seq_stop_g3)(slot_offset);
        return 0;
    }
    if (operation == 1) {
        uint16_t step = (uint16_t)(operand * 2u + 4u);

        w1s_set(slot + 4, (uint16_t)((command & 0xe0u) == 0 ? w1s_get(slot + 4) + step : w1s_get(slot + 4) - step));
    } else if (operation == 4) {
        w1s_set(slot + 6, w1s_get(table + operand * 2u));
    }
    return 1;
}

/* 3952:0548: move a record past its current entry: clear the slide (+1eh), then step the cursor over command
   entries (low bit set) until a note (loaded, returns 1) or a command that ends playback (returns 0). */
int16_t w1_advance_sound_sequence_to_next_note(uint8_t *slots, uint16_t slot_offset, const uint8_t *seq)
{
    uint8_t *slot = slot_of(slots, slot_offset);

    w1s_set(slot + 0x1e, 0);
    do {
        const uint8_t *entry;

        w1s_set(slot + 4, (uint16_t)(w1s_get(slot + 4) + 2u));
        entry = seq + (uint16_t)(w1s_get(slot + 4) - SEQ_BASE);
        if ((entry[0] & 1u) == 0) {
            W1C_CALL(w1c_seq_load_note_g3)(slot_offset);
            return 1;
        }
        if (W1C_CALL(w1c_seq_command_g3)(slot_offset, w1s_get(entry)) == 0) {
            return 0;
        }
    } while (1);
}

/* 3952:0248: set a record up to play the sequence at `sequence` (priority, instrument offset), run its leading
   command entries, load the first note when the cursor ends on one, and mark it playing (state 2). Returns the
   record's offset. */
uint16_t w1_initialize_sound_sequence_slot(uint8_t *slots, uint16_t slot_offset, uint16_t sequence,
                                           int16_t priority, uint16_t instrument, const uint8_t *seq)
{
    uint8_t *slot = slot_of(slots, slot_offset);

    slot[3] = (uint8_t)priority;
    w1s_set(slot + 6, instrument);
    w1s_set(slot, sequence);
    w1s_set(slot + 4, sequence);
    slot[8] = 0;
    slot[0x0a] = slot[9];
    slot[0x0b] = 0;
    w1s_set(slot + 0x1e, 0);
    w1s_set(slot + 0x22, 0);
    slot[0x18] = 0;
    w1s_set(slot + 0x16, 0);
    slot[2] = 1;
    for (;;) {
        const uint8_t *entry = seq + (uint16_t)(w1s_get(slot + 4) - SEQ_BASE);
        uint8_t keep;

        if ((entry[0] & 1u) == 0) {
            break;
        }
        keep = W1C_CALL(w1c_seq_command_g3)(slot_offset, w1s_get(entry));
        w1s_set(slot + 4, (uint16_t)(w1s_get(slot + 4) + 2u));
        if (keep == 0) {
            break;
        }
    }
    if ((seq[(uint16_t)(w1s_get(slot + 4) - SEQ_BASE)] & 1u) == 0) {
        W1C_CALL(w1c_seq_load_note_g3)(slot_offset);
    }
    slot[2] = 2;
    return slot_offset;
}

/* 3952:0158: admit a sequence. Refuse when its instrument's first word (at `instrument`, in the block `inst`
   from INSTRUMENT_BASE) is 1 and the interrupt module reports nonzero; mode 0 refuses a sequence already
   playing, mode 2 stops its copies; then take the first free record or the one of lowest priority below the new
   one, initialise it and return its offset (0 when none). */
uint16_t w1_admit_sound_sequence(uint16_t sequence, uint8_t priority, uint16_t instrument, int16_t mode,
                                 uint8_t *slots, const uint8_t *inst)
{
    uint16_t candidate = 0;
    uint8_t lowest = priority;

    if (w1s_get(inst + (uint16_t)(instrument - INSTRUMENT_BASE)) == 1 && W1C_CALL(w1c_module_byte_g3)() != 0) {
        return 0;
    }
    if (mode == 0 || mode == 2) {
        for (uint16_t i = 0; i < 4; ++i) {
            uint8_t *slot = slots + i * 0x28u;

            if (slot[2] != 0 && w1s_get(slot) == sequence) {
                if (mode == 0) {
                    return 0;
                }
                W1C_CALL(w1c_seq_stop_g3)((uint16_t)(W1_SLOTS + i * 0x28u));
            }
        }
    }
    for (uint16_t i = 0; i < 4; ++i) {
        const uint8_t *slot = slots + i * 0x28u;

        if (slot[2] == 0) {
            candidate = (uint16_t)(W1_SLOTS + i * 0x28u);
            break;
        }
        if (slot[3] < lowest) {
            lowest = slot[3];
            candidate = (uint16_t)(W1_SLOTS + i * 0x28u);
        }
    }
    if (candidate != 0 && (slot_of(slots, candidate)[2] == 0 || slot_of(slots, candidate)[3] < priority)) {
        return W1C_CALL(w1c_seq_init_g3)(candidate, sequence, (int16_t)(int8_t)priority, instrument);
    }
    return 0;
}

/* 3952:0040: when sound is enabled (word at 893ch), look up the instrument offset for `instrument_index` in the
   table at 8bcch (the block `table` starts at 8acch), admit the sequence and re-evaluate priorities. */
uint16_t w1_queue_sound_sequence(uint16_t sequence, int16_t priority, int16_t instrument_index, uint16_t mode,
                                 const uint8_t *enabled, const uint8_t *table)
{
    if (w1s_get(enabled) != 0) {
        uint16_t instrument = w1s_get(table + (uint16_t)(0x8bccu - 0x8accu + 2 * (int)(int8_t)instrument_index));

        if (W1C_CALL(w1c_seq_admit_g3)(sequence, (int16_t)(int8_t)priority, instrument, mode) == 0) {
            return 0;
        }
        W1C_CALL(w1c_seq_promote_g3)();
    }
    return 1;
}

/* 3952:007c: when sound is enabled, set up the three channel records (0..2) with the three sequences at one
   priority and instrument, give them output channels 1..3 and start each. */
uint16_t w1_start_three_sound_sequences(uint16_t sequence1, uint16_t sequence2, uint16_t sequence3,
                                        int16_t priority, int16_t instrument_index, const uint8_t *enabled,
                                        uint8_t *selected, uint8_t *selected_priority, uint8_t *slots,
                                        const uint8_t *table)
{
    const uint16_t sequences[3] = {sequence1, sequence2, sequence3};
    const uint8_t *cell = table + (uint16_t)(0x8bccu - 0x8accu + 2 * (int)(int8_t)instrument_index);

    if (w1s_get(enabled) == 0) {
        return 1;
    }
    w1s_set(selected, W1_SLOTS);
    selected_priority[0] = (uint8_t)priority;
    slots[9] = 0;
    slots[0x28 + 9] = 2;
    slots[0x50 + 9] = 2;
    for (uint16_t i = 0; i < 3; ++i) {
        W1C_CALL(w1c_seq_init_g3)((uint16_t)(W1_SLOTS + i * 0x28u), sequences[i], (int16_t)(int8_t)priority,
                                  w1s_get(cell));
    }
    slots[8] = 1;
    slots[0x28 + 8] = 2;
    slots[0x50 + 8] = 3;
    for (uint16_t i = 0; i < 3; ++i) {
        W1C_CALL(w1c_seq_start_g3)((uint16_t)(W1_SLOTS + i * 0x28u));
    }
    return 1;
}
