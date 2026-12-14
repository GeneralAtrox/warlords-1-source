#include "sound_mixer.h"
#include <string.h>

enum {
    PIT_HZ = 1193182,
    TIMER_PERIOD = 65536,  /* the BIOS timer's PIT divisor: the sequencer's tick */
    SAMPLE_GAIN = 160,     /* about -6 dB per voice for a full-scale sample */
    TONE_LEVEL = 5000      /* the speaker's square wave, under a sample's peak */
};

void w1_mixer_reset(W1Mixer *mixer)
{
    memset(mixer, 0, sizeof *mixer);
    w1_tune_reset(&mixer->tune);
}

void w1_mixer_play(W1Mixer *mixer, const uint8_t *samples, uint32_t count, unsigned rate)
{
    W1MixVoice *slot = &mixer->voice[0];
    uint32_t least = UINT32_MAX;
    if (!samples || !count || !rate) return;
    for (unsigned i = 0; i < W1_MIX_VOICES; ++i) {
        W1MixVoice *v = &mixer->voice[i];
        uint32_t left = v->samples ? v->count - (v->position >> 16) : 0;
        if (left < least) {
            least = left;
            slot = v;
        }
    }
    slot->samples = samples;
    slot->count = count;
    slot->step = (uint32_t)(((uint64_t)rate << 16) / W1_MIX_RATE);
    slot->position = 0;
}

void w1_mixer_stop(W1Mixer *mixer)
{
    for (unsigned i = 0; i < W1_MIX_VOICES; ++i) mixer->voice[i].samples = NULL;
    w1_tune_stop_all(&mixer->tune);
}

int w1_mixer_busy(const W1Mixer *mixer)
{
    for (unsigned i = 0; i < W1_MIX_VOICES; ++i)
        if (mixer->voice[i].samples) return 1;
    for (unsigned i = 0; i < W1_TUNE_CHANNELS; ++i)
        if (mixer->tune.channel[i].state) return 1;
    return 0;
}

/* One frame of a voice, linearly interpolated between source samples. */
static int32_t voice_frame(W1MixVoice *v)
{
    uint32_t index = v->position >> 16;
    if (index >= v->count) {
        v->samples = NULL;
        return 0;
    }
    int32_t a = (int32_t)v->samples[index] - 128;
    int32_t b = index + 1 < v->count ? (int32_t)v->samples[index + 1] - 128 : 0;
    int32_t fraction = (int32_t)(v->position & 0xffffu);
    v->position += v->step;
    return (a * (65536 - fraction) + b * fraction) / 65536 * SAMPLE_GAIN;
}

/* The speaker's square wave at PIT_HZ / divisor, high for the first half period. */
static int32_t tone_frame(W1Mixer *mixer)
{
    uint16_t divisor = mixer->tune.speaker;
    if (!divisor) {
        mixer->tone_phase = 0;
        return 0;
    }
    uint32_t period = (uint32_t)divisor * W1_MIX_RATE;
    if (mixer->tone_phase >= period) mixer->tone_phase %= period;
    int32_t level = mixer->tone_phase < period / 2 ? TONE_LEVEL : -TONE_LEVEL;
    mixer->tone_phase += PIT_HZ;
    return level;
}

void w1_mixer_render(W1Mixer *mixer, int16_t *out, unsigned frames)
{
    const uint32_t tick = (uint32_t)TIMER_PERIOD * W1_MIX_RATE;
    for (unsigned f = 0; f < frames; ++f) {
        mixer->tick_clock += PIT_HZ;
        if (mixer->tick_clock >= tick) {
            mixer->tick_clock -= tick;
            w1_tune_tick(&mixer->tune);
        }
        int32_t sum = tone_frame(mixer);
        for (unsigned i = 0; i < W1_MIX_VOICES; ++i)
            if (mixer->voice[i].samples) sum += voice_frame(&mixer->voice[i]);
        out[f] = (int16_t)(sum > 32767 ? 32767 : sum < -32768 ? -32768 : sum);
    }
}
