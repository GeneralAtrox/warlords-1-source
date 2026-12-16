#include <stdint.h>

/* Demo 1.02 speaker sweeps, 1000:1e11..1000:2019. Each Demo body has the instruction shape of the Retail 1224
   routine it wraps; the operands differ only by relocation: the sound-enabled word is at DS:17a8 (Retail 208c),
   the timing scale cache at DS:06ac (Retail 0792), the sweep data at DS:0000, the BIOS tick reader is
   1fb6:fcaf (Retail 36b9:001f), and the sweep leaves 1000:767a / 1000:76ac are the Demo copies of
   w1_sweepSpeakerSquareWave / w1_sweepSpeakerDataBits. The run-time's checked-stack call (2fac:5392) has no
   effect on game state. These wrappers prove the live Retail C on the Demo entries (blocks/seg_1224_r5.c). */

void w1_sweep_scaled_speaker_square_wave(int16_t first, int16_t last, int16_t step, uint8_t *scale_cache);
void w1_sweep_scaled_speaker_data_bits(int16_t first, int16_t last, int16_t step, uint8_t *scale_cache,
                                       const uint8_t *data);
void w1_repeat_paired_speaker_sweeps(int16_t count, const uint8_t *sound_flag, uint8_t *scale_cache,
                                     const uint8_t *data);
void w1_play_speaker_data_sweep_to_500(const uint8_t *sound_flag, uint8_t *scale_cache, const uint8_t *data);
void w1_play_speaker_square_wave_sweep_to_20(const uint8_t *sound_flag, uint8_t *scale_cache);
void w1_play_speaker_data_sweep_to_350(const uint8_t *sound_flag, uint8_t *scale_cache, const uint8_t *data);

/* 1000:1faa */
void w1_demo_sweep_scaled_speaker_square_wave(int16_t first, int16_t last, int16_t step, uint8_t *scale_cache)
{
    w1_sweep_scaled_speaker_square_wave(first, last, step, scale_cache);
}

/* 1000:1fe2 */
void w1_demo_sweep_scaled_speaker_data_bits(int16_t first, int16_t last, int16_t step, uint8_t *scale_cache,
                                            const uint8_t *data)
{
    w1_sweep_scaled_speaker_data_bits(first, last, step, scale_cache, data);
}

/* 1000:1e11 */
void w1_demo_repeat_paired_speaker_sweeps(int16_t count, const uint8_t *sound_flag, uint8_t *scale_cache,
                                          const uint8_t *data)
{
    w1_repeat_paired_speaker_sweeps(count, sound_flag, scale_cache, data);
}

/* 1000:1e6d */
void w1_demo_play_speaker_data_sweep_to_500(const uint8_t *sound_flag, uint8_t *scale_cache, const uint8_t *data)
{
    w1_play_speaker_data_sweep_to_500(sound_flag, scale_cache, data);
}

/* 1000:1e9e */
void w1_demo_play_speaker_square_wave_sweep_to_20(const uint8_t *sound_flag, uint8_t *scale_cache)
{
    w1_play_speaker_square_wave_sweep_to_20(sound_flag, scale_cache);
}

/* 1000:1ecf */
void w1_demo_play_speaker_data_sweep_to_350(const uint8_t *sound_flag, uint8_t *scale_cache, const uint8_t *data)
{
    w1_play_speaker_data_sweep_to_350(sound_flag, scale_cache, data);
}
