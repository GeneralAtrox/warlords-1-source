#include <stdint.h>

#include "block_hooks.h"
#include "block_io.h"

/* Rebuilds whose original reaches port I/O, a DOS interrupt or an indirect call, checked through
   blocks/block_io.h and the spec's port:, int: and code() declarations. */

/* select_ega_read_write_plane (366c:0014): graphics controller index 4 (read map select) and sequencer index 2
   (map mask) for one plane, each as one word OUT. Returns AX, the sequencer word; the shift is the 8-bit SHL,
   whose count the CPU masks to five bits, so planes 8-31 select no plane. */
uint16_t w1_select_ega_read_write_plane(int16_t plane)
{
    uint8_t number = (uint8_t)plane;
    uint8_t mask = (uint8_t)(1u << (number & 0x1fu));

    w1_port_out(0x3ce, (uint16_t)(((uint16_t)number << 8) | 0x04u), 2);
    w1_port_out(0x3c4, (uint16_t)(((uint16_t)mask << 8) | 0x02u), 2);
    return (uint16_t)(((uint16_t)mask << 8) | 0x02u);
}

/* 366c:0006: wait for the next vertical retrace to start (input status 3DAh bit 3 set), then to end. */
void w1_wait_for_vertical_retrace(void)
{
    while ((w1_port_in(0x3da, 1) & 0x08u) == 0) {
    }
    while ((w1_port_in(0x3da, 1) & 0x08u) != 0) {
    }
}

/* format_current_drive_prefix (1000:01e4): "d:" for the current drive, lower case, into a near buffer. The
   original gets the drive from the run-time's _dos_getdrive (39e5:2f20: INT 21h AH=19h, AL+1 stored as a word);
   the letter is that word's low byte plus 60h. */
void w1_format_current_drive_prefix(uint8_t *text)
{
    W1DosRegs regs = {0};

    regs.ax = 0x1900;
    w1_interrupt(0x21, &regs);
    text[0] = (uint8_t)((uint8_t)(regs.ax + 1u) + 0x60u);
    text[1] = (uint8_t)':';
    text[2] = 0;
}

/* 12b7:01fc: OR of the probe at the far pointer ds:b2de (set at run time to a loaded driver's entry) called
   for lines 7 down to 0. */
W1C_CALLEE_HOOK(int16_t, w1c_driver_line_probe, (int16_t line))

uint16_t w1_combine_driver_line_probes(void)
{
    uint16_t bits = 0;
    int16_t line = 8;

    while (line != 0) {
        line--;
        bits |= (uint16_t)W1C_CALL(w1c_driver_line_probe)(line);
    }
    return bits;
}
