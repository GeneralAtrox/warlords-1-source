#include <stdint.h>

#include "block_io.h"

/* Functions the checker reaches through its input script, near-call entries and mid-run file presence
   (tools/check_input.py, tools/check_calls.py near, tools/check_files.py flip). */

/* 12df:000a. A near fragment of the packed-picture reader 12df:0039: called whenever the read pointer SI has moved.
   While SI is below the window's upper half (the far pointer at the caller's BP+10h, signed compare) nothing happens.
   Else the upper half (count bytes, the caller's BP+14h) moves down to the window's start (the far pointer at BP+0Ch),
   DOS reads the next count bytes from the file (handle at BP+0Ah) into the upper half, and SI moves down by the
   half's distance. Returns the new SI. `window` and `upper` are the two far pointers' bytes, `window_off` and
   `upper_off` their offsets. */
uint16_t w1_refill_packed_picture_window(uint16_t si, uint16_t handle, uint8_t *window, uint16_t window_off,
                                         uint8_t *upper, uint16_t upper_off, uint16_t count)
{
    W1DosRegs regs = {0};
    uint16_t i;

    if ((int16_t)si < (int16_t)upper_off) {
        return si;
    }
    for (i = 0; i < count; ++i) { /* rep movsb: forward, byte by byte */
        window[i] = upper[i];
    }
    regs.ax = 0x3f00u;
    regs.bx = handle;
    regs.cx = count;
    regs.data = upper;
    w1_interrupt(0x21u, &regs);
    return (uint16_t)(si - upper_off + window_off);
}
