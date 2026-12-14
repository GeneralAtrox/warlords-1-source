/* The 3952 note sequencer on the PC speaker, from the block-form rebuilds in blocks/seg_3952*.c. */
#include "speaker_tune.h"
#include <string.h>

const uint16_t w1_feedback_tone[2] = {0x0242, 0x0001};

/* DS:8946: the lowest octave of each pitch, in hertz. */
static const uint8_t pitch_base[16] = {1, 55, 58, 62, 65, 69, 74, 78, 82, 87, 93, 98, 104, 0, 0, 0};

/* DS:A6B4 on the speaker path: 0x122870 / hertz is the PIT divisor (3952:0582). */
enum { SPEAKER_DIVIDEND = 0x122870 };

static int is_note(uint16_t word)
{
    return (word & 1u) == 0;
}

/* 3952:07D2 and 3952:0778: the speaker gate. */
static void silence(W1SpeakerTune *tune)
{
    tune->speaker = 0;
}

static void start_tone(W1SpeakerTune *tune, const W1TuneChannel *c)
{
    if ((c->sequence[c->cursor] & 0x1eu) == 0) return;
    tune->speaker = c->divisor;
}

/* 3952:0366. */
static void stop_channel(W1SpeakerTune *tune, int index)
{
    W1TuneChannel *c = &tune->channel[index];
    if (c->output) silence(tune);
    c->state = 0;
    c->priority = 0;
    if (index == tune->selected) {
        tune->selected = -1;
        tune->selected_priority = 0;
    }
}

/* 3952:0582. A rest sets the channel's priority aside so a quieter channel may sound. */
static void load_note(W1SpeakerTune *tune, int index)
{
    W1TuneChannel *c = &tune->channel[index];
    uint16_t word = c->sequence[c->cursor];
    unsigned length = word >> 8;
    c->remaining = (uint16_t)(length < 2 ? 1 : length - 1);
    if ((word & 0x1eu) == 0 && !c->rest) {
        c->rest = 1;
        c->saved_priority = c->priority;
        c->priority = 0;
        if (index == tune->selected) tune->selected_priority = 0;
    } else if ((word & 0x1eu) != 0 && c->rest) {
        c->rest = 0;
        c->priority = c->saved_priority;
        if (index == tune->selected) tune->selected_priority = c->priority;
    }
    uint32_t hertz = (uint32_t)pitch_base[(word >> 1) & 15u] << ((word >> 5) & 7u);
    c->divisor = (uint16_t)((uint16_t)hertz == 0 ? 0 : SPEAKER_DIVIDEND / (uint16_t)hertz);
}

/* 3952:06B0. Returns 0 when the command ends the sequence. */
static int run_command(W1SpeakerTune *tune, int index, uint16_t command)
{
    W1TuneChannel *c = &tune->channel[index];
    unsigned operation = (command >> 1) & 15u;
    int step = (int)(command >> 8) + 2;
    if (operation == 0) {
        stop_channel(tune, index);
        return 0;
    }
    if (operation == 1) c->cursor = (int16_t)((command & 0xe0u) == 0 ? c->cursor + step : c->cursor - step);
    return 1; /* 4 picks an instrument: its slide and vibrato only act on the Tandy voices. */
}

/* 3952:0548. */
static int next_note(W1SpeakerTune *tune, int index)
{
    W1TuneChannel *c = &tune->channel[index];
    for (;;) {
        ++c->cursor;
        uint16_t word = c->sequence[c->cursor];
        if (is_note(word)) {
            load_note(tune, index);
            return 1;
        }
        if (!run_command(tune, index, word)) return 0;
    }
}

/* 3952:0738. */
static void switch_output(W1SpeakerTune *tune, int outgoing, int incoming)
{
    if (outgoing >= 0) {
        silence(tune);
        tune->channel[outgoing].output = 0;
    }
    tune->channel[incoming].output = 2;
    tune->selected = incoming;
    tune->selected_priority = tune->channel[incoming].priority;
    start_tone(tune, &tune->channel[incoming]);
}

/* 3952:02CE and the tail of 3952:0404. */
static void promote(W1SpeakerTune *tune)
{
    uint8_t highest = 0;
    int candidate = -1;
    for (int i = 0; i < W1_TUNE_CHANNELS; ++i) {
        const W1TuneChannel *c = &tune->channel[i];
        if (c->state == 2 && highest < c->priority) {
            highest = c->priority;
            candidate = i;
        }
    }
    if (tune->selected_priority < highest) switch_output(tune, tune->selected, candidate);
}

/* 3952:0248. */
static void start_channel(W1SpeakerTune *tune, int index, const uint16_t *sequence, uint8_t priority)
{
    W1TuneChannel *c = &tune->channel[index];
    c->priority = priority;
    c->sequence = sequence;
    c->cursor = 0;
    c->output = 0;
    c->rest = 0;
    c->state = 1;
    for (;;) {
        uint16_t word = c->sequence[c->cursor];
        if (is_note(word)) break;
        int keep = run_command(tune, index, word);
        ++c->cursor;
        if (!keep) break;
    }
    if (is_note(c->sequence[c->cursor])) load_note(tune, index);
    c->state = 2;
}

void w1_tune_reset(W1SpeakerTune *tune)
{
    memset(tune, 0, sizeof *tune);
    tune->selected = -1;
}

int w1_tune_queue(W1SpeakerTune *tune, const uint16_t *sequence, uint8_t priority, int mode)
{
    int candidate = -1;
    uint8_t lowest = priority;
    if (mode == 0 || mode == 2) {
        for (int i = 0; i < W1_TUNE_CHANNELS; ++i) {
            if (tune->channel[i].state == 0 || tune->channel[i].sequence != sequence) continue;
            if (mode == 0) return 0;
            stop_channel(tune, i);
        }
    }
    for (int i = 0; i < W1_TUNE_CHANNELS; ++i) {
        const W1TuneChannel *c = &tune->channel[i];
        if (c->state == 0) {
            candidate = i;
            break;
        }
        if (c->priority < lowest) {
            lowest = c->priority;
            candidate = i;
        }
    }
    if (candidate < 0) return 0;
    if (tune->channel[candidate].state != 0) stop_channel(tune, candidate);
    start_channel(tune, candidate, sequence, priority);
    promote(tune);
    return 1;
}

/* 3952:046E for a plain speaker note: the slide and vibrato fields stay zero. */
static void tick_channel(W1SpeakerTune *tune, int index)
{
    W1TuneChannel *c = &tune->channel[index];
    uint16_t left = c->remaining;
    c->remaining = (uint16_t)(left - 1u);
    if (left != 0) return;
    if (c->output) silence(tune);
    if (next_note(tune, index) && c->output) start_tone(tune, c);
}

void w1_tune_tick(W1SpeakerTune *tune)
{
    for (int i = 0; i < W1_TUNE_CHANNELS; ++i)
        if (tune->channel[i].state == 2) tick_channel(tune, i);
    promote(tune);
}

void w1_tune_stop_all(W1SpeakerTune *tune)
{
    for (int i = 0; i < W1_TUNE_CHANNELS; ++i)
        if (tune->channel[i].state != 0) stop_channel(tune, i);
}
