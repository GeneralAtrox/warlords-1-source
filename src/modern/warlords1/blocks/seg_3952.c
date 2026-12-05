#include <stdint.h>

#include "block_words.h"

/* 3952:0582. Loads the current note of a sound sequence channel. `sequence` is the DGROUP block from 0x6000
   that holds the channel record, its note data and its mode word. Channel words: +4 the note pointer, +6 the
   mode pointer, +0x1a the note's remaining duration, +0x1c the tone; bytes: +3 priority, +0xb rest flag, +0xc
   saved priority. A note word's bits 1..4 pick the pitch table entry, bits 5..7 the shift, bits 8..15 the
   duration; no pitch bits means a rest. `speaker_mode` is DGROUP 0x870a, `active_channel` 0x893e, `priority`
   0x8940, `pitch_table` 0x8946 and `dividend` the long at 0xa6b4 (playback mode 0's numerator). The tone is
   the low word of the 32-bit quotient the runtime's long divide (39e5:301e) returns for a 16-bit divisor. That
   routine is stdcall (it pops its own arguments), which the checker's callee hooks cannot run, so its quotient
   is computed here; a zero divisor, which would fault in the original, gives 0. */

#define SEQ 0x6000u

static uint16_t word(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

void w1_load_sound_sequence_note(uint16_t channel, uint8_t *sequence, const uint8_t *speaker_mode,
                                 const uint8_t *active_channel, uint8_t *priority, const uint8_t *pitch_table,
                                 const uint8_t *dividend)
{
    uint8_t *ch = sequence + ((int32_t)channel - SEQ);
    const uint16_t note_address = w1b_word(sequence, SEQ, (uint16_t)(channel + 4u));
    const uint8_t *note = sequence + ((int32_t)note_address - SEQ);
    const uint16_t mode = w1b_word(sequence, SEQ, w1b_word(sequence, SEQ, (uint16_t)(channel + 6u)));
    uint16_t encoded = word(note);

    w1b_put(sequence, SEQ, (uint16_t)(channel + 0x1au), (uint16_t)((encoded >> 8) < 2u ? 1u : (uint16_t)(note[1] - 1u)));
    if ((encoded & 0x1eu) == 0 && ch[0x0b] == 0) {
        ch[0x0b] = 1;
        if (word(speaker_mode) == 0) {
            ch[0x0c] = ch[3];
            ch[3] = 0;
            if (channel == word(active_channel)) {
                priority[0] = 0;
            }
        }
    } else if ((word(note) & 0x1eu) != 0 && ch[0x0b] != 0) {
        ch[0x0b] = 0;
        if (word(speaker_mode) == 0) {
            ch[3] = ch[0x0c];
            if (channel == word(active_channel)) {
                priority[0] = ch[3];
            }
        }
    }

    if (mode != 0 && mode != 2) {
        return;
    }
    encoded = word(note);
    const uint16_t divisor = (uint16_t)((uint32_t)pitch_table[(encoded >> 1) & 0x0fu] << ((encoded >> 5) & 7u));
    const uint32_t numerator = mode == 0 ? ((uint32_t)word(dividend + 2) << 16) | word(dividend) : 0x1b4e3u;
    uint16_t tone = divisor == 0 ? 0 : (uint16_t)(numerator / divisor);

    if (mode == 2 && tone > 0x3ffu) {
        tone = 0x3ffu;
    }
    w1b_put(sequence, SEQ, (uint16_t)(channel + 0x1cu), tone);
}
