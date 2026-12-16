#include <stdint.h>
#include "block_edition.h"

#include "block_io.h"

/* Sampled-effect timer and its interrupt vector (segment 1fe3). The saved vector lives in the code segment
   (1fe3:0026, offset then segment), which the original reaches as CS:0026; `saved` is that 4-byte block.
   CODE_SEGMENT is 1fe3h as the checker loads it (Ghidra segment minus 1000h); the value reaches the INT 21h
   AH=25h log as DS. */
#define CODE_SEGMENT W1C_ADDR(0x0fe3u, 0x0000u)

static uint16_t word_at(const uint8_t *block, unsigned at)
{
    return (uint16_t)(block[at] | (block[at + 1] << 8));
}

/* 1fe3:0008. Program PIT channel 0: mode byte 34h, divisor low then high. Returns the high byte in both halves. */
uint16_t w1_set_effect_timer_divisor(uint16_t divisor)
{
    w1_port_out(0x43, 0x34, 1);
    w1_port_out(0x40, (uint16_t)(divisor & 0xffu), 1);
    w1_port_out(0x40, (uint16_t)(divisor >> 8), 1);
    return (uint16_t)(((divisor >> 8) << 8) | (divisor >> 8));
}

/* 1fe3:002e. Once (flag at ds:3bea): remember vector 08h (INT 21h AH=35h answers ES:BX, stored offset then
   segment) and set it to the handler at offset 001ah of this segment (AH=25h with DS:DX), through _setIntr (368a:0010). */
void w1_install_effect_timer_handler(uint8_t *installed, uint8_t *saved)
{
    W1DosRegs get = {0};
    W1DosRegs set = {0};

    if (installed[0] != 0) {
        return;
    }
    installed[0] = 1;
    get.ax = 0x3508;
    w1_interrupt(0x21, &get);
    saved[0] = (uint8_t)get.bx;
    saved[1] = (uint8_t)(get.bx >> 8);
    saved[2] = (uint8_t)get.es;
    saved[3] = (uint8_t)(get.es >> 8);
    set.ax = 0x2508;
    set.dx = W1C_ADDR(0x001a, 0xd42e);
    set.ds = CODE_SEGMENT;
    w1_interrupt(0x21, &set);
}

/* 1fe3:0054. If installed: clear the flag and give vector 08h back (INT 21h AH=25h, DS:DX the saved vector). */
void w1_restore_effect_timer_handler(uint8_t *installed, const uint8_t *saved)
{
    W1DosRegs set = {0};

    if (installed[0] == 0) {
        return;
    }
    installed[0] = 0;
    set.ax = 0x2508;
    set.dx = word_at(saved, 0);
    set.ds = word_at(saved, 2);
    w1_interrupt(0x21, &set);
}
