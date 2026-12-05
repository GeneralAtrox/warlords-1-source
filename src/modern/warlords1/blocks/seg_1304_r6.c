#include <stdint.h>

#include "block_io.h"

/* The 1304 DOS file stubs, continued (seg_1304_r5.c has open, close and filelength). */

/* 1304:0051. Write `count` bytes of the far buffer to the handle (AH=40h); AX as DOS left it, FFFFh when the
   call failed (carry). */
uint16_t w1_write(uint16_t handle, const uint8_t *buffer, uint16_t count)
{
    W1DosRegs regs = {0};

    regs.ax = 0x4000;
    regs.bx = handle;
    regs.cx = count;
    regs.data = (void *)buffer;
    w1_interrupt(0x21, &regs);
    return (regs.flags & W1_FLAG_CARRY) != 0 ? 0xffff : regs.ax;
}

/* 1304:0070. Read up to `count` bytes from the handle into the far buffer (AH=3Fh); AX, or FFFFh on carry. */
uint16_t w1_read(uint16_t handle, uint8_t *buffer, uint16_t count)
{
    W1DosRegs regs = {0};

    regs.ax = 0x3f00;
    regs.bx = handle;
    regs.cx = count;
    regs.data = buffer;
    w1_interrupt(0x21, &regs);
    return (regs.flags & W1_FLAG_CARRY) != 0 ? 0xffff : regs.ax;
}

/* 1304:008f. Move the file pointer (AH=42h): the 32-bit offset low word, high word, then the origin. Returns
   DX:AX exactly as DOS left them (an error leaves its code in AX and DX as it was). */
uint32_t w1_seekDosFile(uint16_t handle, uint16_t offset_low, uint16_t offset_high, uint16_t origin)
{
    W1DosRegs regs = {0};

    regs.ax = (uint16_t)(0x4200u | (origin & 0xffu));
    regs.bx = handle;
    regs.cx = offset_high;
    regs.dx = offset_low;
    w1_interrupt(0x21, &regs);
    return ((uint32_t)regs.dx << 16) | regs.ax;
}
