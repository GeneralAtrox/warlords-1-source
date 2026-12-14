#ifndef WARLORDS1_SPEAKER_TUNE_H
#define WARLORDS1_SPEAKER_TUNE_H

#include <stdint.h>

/* The original four-channel note sequencer (segment 3952) on its PC-speaker path (DS:870A = 0).
 *
 * A sequence is a list of 16-bit words. Bit 0 clear is a note: bits 1..4 pick the pitch from the
 * table at DS:8946 (0 is a rest), bits 5..7 shift it up by octaves, and the high byte is the length
 * in timer ticks (18.2 per second; under 2 counts as 2). Bit 0 set is a command: (word >> 1) & 15
 * is 0 to end, 1 to jump back or forward, 4 to change instrument. Only one channel sounds at a time
 * on the speaker: the playing one with the highest priority. */

enum { W1_TUNE_CHANNELS = 4 };

typedef struct {
    const uint16_t *sequence; /* +0: the queued sequence, the key that restart mode 2 stops */
    int16_t cursor;           /* +4: index of the current word */
    uint16_t remaining;       /* +1A: ticks left of the current note, minus one */
    uint16_t divisor;         /* +1C: PIT channel 2 divisor of the current note */
    uint8_t state;            /* +2: 0 free, 1 being set up, 2 playing */
    uint8_t priority;         /* +3 */
    uint8_t output;           /* +8: nonzero while this channel drives the speaker */
    uint8_t rest;             /* +B */
    uint8_t saved_priority;   /* +C: the priority a rest sets aside */
} W1TuneChannel;

typedef struct {
    W1TuneChannel channel[W1_TUNE_CHANNELS];
    int selected;              /* DS:893E: the channel on the speaker, or -1 */
    uint8_t selected_priority; /* DS:8940 */
    uint16_t speaker;          /* the speaker's PIT divisor, 0 while the gate is off */
} W1SpeakerTune;

/* DS:89FE, played by 1224:0004 (playFeedbackTone) at priority 1 with restart mode 2: one 220 Hz
 * note of two ticks, then the end command. */
extern const uint16_t w1_feedback_tone[2];

void w1_tune_reset(W1SpeakerTune *tune);
/* 3952:0040 and 3952:0158. Mode 0 refuses a sequence already playing; mode 2 restarts it.
 * Returns 1 when a channel took the sequence. */
int w1_tune_queue(W1SpeakerTune *tune, const uint16_t *sequence, uint8_t priority, int mode);
/* 3952:0404: one timer tick of every playing channel, then the priority hand-over. */
void w1_tune_tick(W1SpeakerTune *tune);
/* 3952:039A: stop every channel. */
void w1_tune_stop_all(W1SpeakerTune *tune);

#endif
