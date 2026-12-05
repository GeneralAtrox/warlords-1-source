#include <stdint.h>

#include "hooks_r5g1.h"

/* 1260:047a. Read one video DAC register with INT 10h AX=1015h (BX = register number), through the run-time's
   int86 wrapper (39e5:23ce), and store the returned red (DH), green (CH) and blue (CL) as zero-extended words. */
void w1_read_bios_dac_palette_entry(uint16_t index, uint8_t *red, uint8_t *green, uint8_t *blue)
{
    uint8_t regs[14] = {0};

    regs[0] = 0x15;
    regs[1] = 0x10;
    regs[2] = (uint8_t)index;
    regs[3] = (uint8_t)(index >> 8);
    W1C_CALL(w1c_int86_g1)(0x10, regs, regs);
    green[0] = regs[5];
    green[1] = 0;
    blue[0] = regs[4];
    blue[1] = 0;
    red[0] = regs[7];
    red[1] = 0;
}
