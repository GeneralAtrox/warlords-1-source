#ifndef WARLORDS1_SOUND_MIXER_H
#define WARLORDS1_SOUND_MIXER_H

#include <stdint.h>
#include "speaker_tune.h"

/* A software mixer for the Windows build. The original froze the game while a sample played
 * (1FAC:00F8 hooks the timer and loops on HLT) and so never heard a speaker note under a sample;
 * here the 3952 sequencer's speaker output and up to W1_MIX_VOICES samples sound together. */

enum { W1_MIX_RATE = 22050, W1_MIX_VOICES = 4 };

typedef struct {
    const uint8_t *samples; /* unsigned 8-bit, centred on 128 */
    uint32_t count;
    uint32_t step;          /* source samples per output frame, 16.16 */
    uint32_t position;      /* 16.16 */
} W1MixVoice;

typedef struct {
    W1MixVoice voice[W1_MIX_VOICES];
    W1SpeakerTune tune;
    uint32_t tick_clock; /* PIT clocks x 22050 since the last sequencer tick */
    uint32_t tone_phase; /* PIT clocks x 22050 into the speaker's square wave */
} W1Mixer;

void w1_mixer_reset(W1Mixer *mixer);
/* Start a sample. The buffer must outlive its playback. A full mixer replaces the voice
 * nearest its end. */
void w1_mixer_play(W1Mixer *mixer, const uint8_t *samples, uint32_t count, unsigned rate);
/* Stop every sample and every speaker channel at once (Alt+M). */
void w1_mixer_stop(W1Mixer *mixer);
/* Mix `frames` mono 16-bit frames at W1_MIX_RATE, running the sequencer at the BIOS
 * timer's 1193182 / 65536 Hz. */
void w1_mixer_render(W1Mixer *mixer, int16_t *out, unsigned frames);
/* 1 while any sample or speaker note is sounding. */
int w1_mixer_busy(const W1Mixer *mixer);

#endif
