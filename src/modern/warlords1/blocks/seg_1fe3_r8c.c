#include <stdint.h>

#include "block_io.h"

/* Effect sample players (segment 1fe3), round 8 batch c. Each one plays an 8-bit sample buffer through PIT channel
   2 and the PC speaker, one sample per timer tick: the original HLTs until the next interrupt (the effect timer
   handler 1fe3:002e installs), and the checker resumes an HLT at once, so the comparison covers the port writes
   in order, not their timing. The far buffer is `samples`; `active` is the word at 1fe3:0006 (code segment) the
   players clear when they finish. */

static void start_speaker(void)
{
    w1_port_out(0x43, 0xb0, 1);
    w1_port_out(0x42, 0xff, 1);
    w1_port_out(0x42, 0x00, 1);
    w1_port_out(0x43, 0x90, 1);
    w1_port_out(0x61, (uint8_t)w1_port_in(0x61, 1) | 3, 1);
}

/* 1fe3:009c then the clear of 1fe3:0006: channel 2 back to square-wave mode with divisor 2. */
static void stop_speaker(uint8_t *active)
{
    w1_port_out(0x43, 0xb6, 1);
    w1_port_out(0x42, 0x02, 1);
    w1_port_out(0x42, 0x00, 1);
    active[0] = 0;
    active[1] = 0;
}

static void write_sample(uint8_t value)
{
    w1_port_out(0x42, value, 1);
    w1_port_out(0x42, value, 1);
}

/* 1fe3:00f0. Play `count` samples (0 means 65536, LOOP) at half the tick rate: each sample on two ticks. */
void w1_play_effect_samples_r8c(const uint8_t *samples, uint16_t count, uint8_t *active)
{
    uint16_t i = 0;

    start_speaker();
    do {
        uint8_t value = samples[i++];

        write_sample(value);
        write_sample(value);
    } while (--count != 0);
    stop_speaker(active);
}

/* 1fe3:0139. Play `count` samples at a third of the rate: each sample is written on three ticks in a row. */
void w1_play_effect_samples_slow_r8c(const uint8_t *samples, uint16_t count, uint8_t *active)
{
    uint16_t i = 0;

    start_speaker();
    do {
        uint8_t value = samples[i++];

        write_sample(value);
        write_sample(value);
        write_sample(value);
    } while (--count != 0);
    stop_speaker(active);
}

/* 1fe3:0186. Play `count` samples, then repeat the last `repeat` of them, for `total` samples in all (0 means
   65536); then glide the output level from the last sample towards 1Fh in steps of two (signed bytes), one step
   per tick, unless it already lies in 1Dh..21h. */
void w1_play_effect_samples_looped_r8c(const uint8_t *samples, uint16_t count, uint16_t repeat, uint16_t total,
                                       uint8_t *active)
{
    uint16_t i = 0;
    int8_t level;

    start_speaker();
    for (;;) {
        level = (int8_t)samples[i++];
        write_sample((uint8_t)level);
        if (--total == 0) {
            break;
        }
        if (--count == 0) {
            count = repeat;
            i = (uint16_t)(i - repeat);
        }
    }
    if (level > 0x21) {
        do {
            level = (int8_t)(level - 2);
            write_sample((uint8_t)level);
        } while (level > 0x1f);
    } else if (level < 0x1d) {
        do {
            level = (int8_t)(level + 2);
            write_sample((uint8_t)level);
        } while (level < 0x1f);
    }
    stop_speaker(active);
}
