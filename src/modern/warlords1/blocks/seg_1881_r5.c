#include <stdint.h>

#include "block_io.h"

/* PC speaker sweeps (1881:000e and 1881:0040). Port 61h bit 0 is cleared first, bit 1 is the speaker. Each
   half-period is a LOOP countdown of twice the sweep value, a 16-bit count where zero runs 65536 times. */

static void speaker_delay(uint16_t sweep)
{
    volatile uint16_t countdown = (uint16_t)(sweep << 1);

    do {
        countdown = (uint16_t)(countdown - 1u);
    } while (countdown != 0);
}

/* 1881:000e. Toggle bit 1 high then low for each sweep value from first to last (signed compare) in steps of
   step (16-bit wrap); a first value of zero starts at one. Returns AL, the last value written to 61h. */
uint8_t w1_sweepSpeakerSquareWave(int16_t first, int16_t last, int16_t step)
{
    uint16_t sweep = (uint16_t)first;
    uint8_t speaker = (uint8_t)w1_port_in(0x61, 1);

    speaker = (uint8_t)(speaker & 0xfeu);
    w1_port_out(0x61, speaker, 1);
    if (sweep == 0) {
        sweep = 1;
    }
    while ((int16_t)sweep <= last) {
        speaker = (uint8_t)w1_port_in(0x61, 1);
        w1_port_out(0x61, (uint8_t)(speaker | 2u), 1);
        speaker_delay(sweep);
        speaker = (uint8_t)w1_port_in(0x61, 1);
        speaker = (uint8_t)(speaker & 0xfdu);
        w1_port_out(0x61, speaker, 1);
        speaker_delay(sweep);
        sweep = (uint16_t)(sweep + (uint16_t)step);
    }
    return speaker;
}

/* 1881:0040. The same sweep, but bit 1 follows bit 0 of successive bytes read from DS:0000 (the data block
   is the DGROUP bytes from offset 0); one write and one delay per sweep value. Returns AL. */
uint8_t w1_sweepSpeakerDataBits(int16_t first, int16_t last, int16_t step, const uint8_t *data)
{
    uint16_t sweep = (uint16_t)first;
    uint16_t offset = 0;
    uint8_t speaker = (uint8_t)w1_port_in(0x61, 1);

    speaker = (uint8_t)(speaker & 0xfeu);
    w1_port_out(0x61, speaker, 1);
    if (sweep == 0) {
        sweep = 1;
    }
    while ((int16_t)sweep <= last) {
        uint8_t bit = (uint8_t)(data[offset] & 1u);

        offset = (uint16_t)(offset + 1u);
        speaker = (uint8_t)w1_port_in(0x61, 1);
        speaker = bit ? (uint8_t)(speaker | 2u) : (uint8_t)(speaker & 0xfdu);
        w1_port_out(0x61, speaker, 1);
        speaker_delay(sweep);
        sweep = (uint16_t)(sweep + (uint16_t)step);
    }
    return speaker;
}
