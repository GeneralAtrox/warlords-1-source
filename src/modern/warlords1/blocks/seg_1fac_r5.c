#include <stdint.h>

#include "block_hooks.h"
#include "block_io.h"

/* PC speaker ports and the BIOS tick wait (segment 1fac), checked through block_io.h. */

/* 1fac:0064. Set (any nonzero low byte of the argument) or clear the two speaker bits 0 and 1 of port 61h,
   keeping the others; returns the byte written, widened to a word (AH is cleared after the IN). */
uint16_t w1_set_pc_speaker_enabled_1fac(uint16_t enable)
{
    uint16_t bits = (uint16_t)(w1_port_in(0x61, 1) & 0xffu);

    bits = ((uint8_t)enable == 0) ? (uint16_t)(bits & 0xfcu) : (uint16_t)(bits | 3u);
    w1_port_out(0x61, bits, 1);
    return bits;
}

/* 1fac:0088. PIT mode command for the channel-select bits (argument shifted left 6, or 36h, low byte
   written to port 43h), then the divisor low byte and high byte to port 42h. Returns the divisor's high byte. */
uint16_t w1_program_pc_speaker_timer(uint16_t channel_bits, uint16_t divisor)
{
    w1_port_out(0x43, (uint16_t)(uint8_t)((uint16_t)(channel_bits << 6) | 0x36u), 1);
    w1_port_out(0x42, (uint16_t)(divisor & 0xffu), 1);
    w1_port_out(0x42, (uint16_t)(divisor >> 8), 1);
    return (uint16_t)(divisor >> 8);
}

/* 1fac:00aa. Wait until the BIOS tick count (39e5:2ef2 mode 0: INT 1Ah AH=0, low word then high word)
   reaches the first reading plus the signed interval. The deadline compare is a signed 32-bit one. */
W1C_CALLEE_HOOK(uint16_t, w1c_read_bios_ticks_g2, (int16_t mode, uint8_t *ticks))

static int32_t read_ticks(void)
{
    uint8_t ticks[4];

    (void)W1C_CALL(w1c_read_bios_ticks_g2)(0, ticks);
    return (int32_t)((uint32_t)ticks[0] | ((uint32_t)ticks[1] << 8) | ((uint32_t)ticks[2] << 16) |
                     ((uint32_t)ticks[3] << 24));
}

void w1_wait_for_bios_ticks(int16_t interval)
{
    int32_t now = read_ticks();
    const int32_t deadline = (int32_t)((uint32_t)now + (uint32_t)(int32_t)interval);

    while (deadline > now) {
        now = read_ticks();
    }
}
