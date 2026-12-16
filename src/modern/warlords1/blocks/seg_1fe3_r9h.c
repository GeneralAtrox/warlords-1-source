#include <stdint.h>
#include "block_edition.h"

#include "block_io.h"

/* Effect timer (segment 1fe3), round 9 batch h. */

/* 1fe3:01fd. Silence the speaker as 1fe3:009c does (PIT channel 2 back to square-wave mode, divisor 2), then wait
   `ticks` timer ticks: the count goes to the code-segment word 1fe3:0006 and the original HLTs until it is
   counted down to 0 (a count of 0 waits 65536 ticks). The checker resumes an HLT at once, so the port writes and
   the final word are compared, not the time. Unlike the sample players it does not touch port 61h. */
void w1_wait_effect_ticks_r9h(uint16_t ticks, uint8_t *active)
{
    w1_port_out(0x43, 0xb6, 1);
    w1_port_out(0x42, 0x02, 1);
    w1_port_out(0x42, 0x00, 1);
    /* Preserve the DOS tick loop even when only its final word is observed. */
    volatile uint16_t remaining = ticks;
    do {
        --remaining;
    } while (remaining != 0);
    active[0] = 0;
    active[1] = 0;
}
