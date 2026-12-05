#include <stdint.h>

#include "block_io.h"

/* The 1304 DOS file stubs: each is a few instructions around INT 21h. */

/* 1304:000a. Open `name` (a far pointer) read/write; with flag bit 3 set, first try to create it (AH=3Ch,
   attributes 0) and return that handle if it worked. Returns the handle, or FFFFh when the open fails. */
uint16_t w1_open(const uint8_t *name, uint16_t flags)
{
    W1DosRegs regs = {0};

    if ((flags & 8u) != 0) {
        regs.ax = 0x3c00;
        regs.cx = 0;
        regs.data = (void *)name;
        w1_interrupt(0x21, &regs);
        if ((regs.flags & W1_FLAG_CARRY) == 0) {
            return regs.ax;
        }
    }
    regs.flags = 0;
    regs.ax = 0x3d02;
    regs.data = (void *)name;
    w1_interrupt(0x21, &regs);
    if ((regs.flags & W1_FLAG_CARRY) != 0) {
        return 0xffff;
    }
    return regs.ax;
}

/* 1304:003d. Close the handle (AH=3Eh) and return AX as DOS left it. */
uint16_t w1_close(uint16_t handle)
{
    W1DosRegs regs = {0};

    regs.ax = 0x3e00;
    regs.bx = handle;
    w1_interrupt(0x21, &regs);
    return regs.ax;
}

/* 1304:00ac. File length: the current position (AH=42h, AL=1), then the end (AL=2), then back to the saved
   position (AL=0); returns DX:AX of the seek to the end, or 0 when the first seek fails. */
uint32_t w1_filelength(uint16_t handle)
{
    W1DosRegs regs = {0};
    uint16_t position_low, position_high;
    uint32_t length;

    regs.ax = 0x4201;
    regs.bx = handle;
    w1_interrupt(0x21, &regs);
    if ((regs.flags & W1_FLAG_CARRY) != 0) {
        return 0;
    }
    position_low = regs.ax;
    position_high = regs.dx;
    regs.flags = 0;
    regs.ax = 0x4202;
    regs.bx = handle;
    regs.cx = 0;
    regs.dx = 0;
    w1_interrupt(0x21, &regs);
    length = ((uint32_t)regs.dx << 16) | regs.ax;
    regs.flags = 0;
    regs.ax = 0x4200;
    regs.bx = handle;
    regs.cx = position_high;
    regs.dx = position_low;
    w1_interrupt(0x21, &regs);
    return length;
}
