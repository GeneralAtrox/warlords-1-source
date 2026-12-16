#include <stdint.h>
#include "block_edition.h"

#include "block_words.h"
#include "hooks_r5g1.h"

/* The 1224 sound helpers. Each starts with the run-time's checked-stack call (39e5:0264), which has no effect
   on game state and is not repeated here. The sound-enabled word is at ds:208c; the speaker timing scale is
   cached at ds:0792 (-1 until measured). */

uint8_t w1_sweepSpeakerSquareWave(int16_t first, int16_t last, int16_t step);
uint8_t w1_sweepSpeakerDataBits(int16_t first, int16_t last, int16_t step, const uint8_t *data);

static uint16_t word_at(const uint8_t *block)
{
    return (uint16_t)(block[0] | ((uint16_t)block[1] << 8));
}

/* 1224:0004. Queue the built-in feedback tone (sequence at ds:89fe, restart mode 2) when sound is on. */
void w1_playFeedbackTone(const uint8_t *sound_flag)
{
    if (word_at(sound_flag) != 0) {
        W1C_CALL(w1c_queue_sound_sequence_g1)(W1C_ADDR(0x89feu, 0x7ed4u), 1, 0, 2);
    }
}

/* 1224:0246. The speaker timing scale: on the first call count the polls of the BIOS tick (INT 1Ah through
   36b9:001f) between the first tick change and the next, store count/256 (at least 1) at ds:0792 and return
   it; afterwards return the stored value. The tick compare is signed on the high word, unsigned on the low. */
static int tick_after(uint16_t high, uint16_t low, uint16_t base_high, uint16_t base_low)
{
    if ((int16_t)high != (int16_t)base_high) {
        return (int16_t)high > (int16_t)base_high;
    }
    return low > base_low;
}

int16_t w1_get_speaker_timing_scale(uint8_t *scale_cache)
{
    uint8_t ticks[4];
    uint16_t base_low, base_high, count = 0, scale;
    uint32_t now;

    if (word_at(scale_cache) != 0xffffu) {
        return (int16_t)word_at(scale_cache);
    }
    W1C_CALL(w1c_read_bios_ticks_g1)(ticks);
    base_low = (uint16_t)(ticks[0] | (ticks[1] << 8));
    base_high = (uint16_t)(ticks[2] | (ticks[3] << 8));
    do {
        now = W1C_CALL(w1c_read_bios_ticks_g1)(0);
    } while (!tick_after((uint16_t)(now >> 16), (uint16_t)now, base_high, base_low));
    base_low = (uint16_t)(base_low + 1u);
    if (base_low == 0) {
        base_high = (uint16_t)(base_high + 1u);
    }
    for (;;) {
        now = W1C_CALL(w1c_read_bios_ticks_g1)(0);
        if (tick_after((uint16_t)(now >> 16), (uint16_t)now, base_high, base_low)) {
            break;
        }
        count = (uint16_t)(count + 1u);
    }
    scale = (uint16_t)(count >> 8);
    scale = scale == 0 ? 1u : scale;
    scale_cache[0] = (uint8_t)scale;
    scale_cache[1] = (uint8_t)(scale >> 8);
    return (int16_t)scale;
}

/* 1224:01d2 and 020a. Multiply all three sweep arguments by the timing scale (low 16 bits) and sweep. */
void w1_sweep_scaled_speaker_square_wave(int16_t first, int16_t last, int16_t step, uint8_t *scale_cache)
{
    int16_t scale = w1_get_speaker_timing_scale(scale_cache);

    w1_sweepSpeakerSquareWave((int16_t)(first * scale), (int16_t)(last * scale), (int16_t)(step * scale));
}

void w1_sweep_scaled_speaker_data_bits(int16_t first, int16_t last, int16_t step, uint8_t *scale_cache,
                                       const uint8_t *data)
{
    int16_t scale = w1_get_speaker_timing_scale(scale_cache);

    w1_sweepSpeakerDataBits((int16_t)(first * scale), (int16_t)(last * scale), (int16_t)(step * scale), data);
}

/* 1224:0039. With sound on, `count` times (a 16-bit countdown) a square-wave sweep then a data-bit sweep. */
void w1_repeat_paired_speaker_sweeps(int16_t count, const uint8_t *sound_flag, uint8_t *scale_cache,
                                     const uint8_t *data)
{
    uint16_t left = (uint16_t)count;

    if (word_at(sound_flag) == 0) {
        return;
    }
    while (left != 0) {
        left--;
        w1_sweep_scaled_speaker_square_wave(0, 1000, 0x32, scale_cache);
        w1_sweep_scaled_speaker_data_bits(0, 1000, 0x78, scale_cache, data);
    }
}

/* 1224:0095. Data-bit sweep 0..500 step 1 when sound is on. */
void w1_play_speaker_data_sweep_to_500(const uint8_t *sound_flag, uint8_t *scale_cache, const uint8_t *data)
{
    if (word_at(sound_flag) != 0) {
        w1_sweep_scaled_speaker_data_bits(0, 500, 1, scale_cache, data);
    }
}

/* 1224:00c6. Square-wave sweep 0..20 step 5 when sound is on. */
void w1_play_speaker_square_wave_sweep_to_20(const uint8_t *sound_flag, uint8_t *scale_cache)
{
    if (word_at(sound_flag) != 0) {
        w1_sweep_scaled_speaker_square_wave(0, 20, 5, scale_cache);
    }
}

/* 1224:00f7. Data-bit sweep 0..350 step 20 when sound is on. */
void w1_play_speaker_data_sweep_to_350(const uint8_t *sound_flag, uint8_t *scale_cache, const uint8_t *data)
{
    if (word_at(sound_flag) != 0) {
        w1_sweep_scaled_speaker_data_bits(0, 350, 20, scale_cache, data);
    }
}

/* 1224:0128. Sound start-up: the interrupt vector hook (39d7:0030), then the driver choice (3952:0000). */
void w1_initialize_sound_services(void)
{
    W1C_CALL(w1c_sound_vector_install_g1)();
    W1C_CALL(w1c_sound_driver_select_g1)();
}

/* 1224:0145. The built-in sequence at ds:8a8e: queued as it is when ds:870a is zero, otherwise played with
   the two further sequences at 8b16 and 8b76. */
void w1_dispatch_builtin_sound_sequence(const uint8_t *driver_flag)
{
    if (word_at(driver_flag) == 0) {
        W1C_CALL(w1c_queue_sound_sequence_g1)(W1C_ADDR(0x8a8eu, 0x7f64u), 1, 0, 2);
    } else {
        W1C_CALL(w1c_play_sound_triple_g1)(W1C_ADDR(0x8a8eu, 0x7f64u), W1C_ADDR(0x8b16u, 0x7fecu), W1C_ADDR(0x8b76u, 0x804cu), 1, 0, 2);
    }
}

/* 1224:019d. Stop the sound channels. */
void w1_stop_sound_channels_wrapper(void)
{
    W1C_CALL(w1c_stop_sound_channels_g1)();
}

/* 1224:01b5. Sound shut-down: stop the channels, then restore the interrupt vector. */
void w1_shut_down_sound_services(void)
{
    W1C_CALL(w1c_stop_sound_channels_g1)();
    W1C_CALL(w1c_sound_vector_restore_g1)();
}
