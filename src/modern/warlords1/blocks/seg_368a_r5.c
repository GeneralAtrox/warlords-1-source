#include <stdint.h>
#include "block_edition.h"

#include "block_io.h"

/* Interrupt vector install and restore for the keyboard, break and critical-error handlers (segment 368a).
   _setIntr (368a:0010) takes its work in registers (AL the vector, DI the save slot, DX the handler, DS = ES =
   the code segment), so it is not checked alone: each installer below does its steps inline. The saved vectors
   are in the code segment at 368a:0000.. (offset then segment); `saved` is that block (16 bytes here). */
#define CODE_SEGMENT W1C_ADDR(0x268au, 0x0fb6u) /* 368ah as the checker loads it (Ghidra segment minus 1000h) */

static uint16_t word_at(const uint8_t *block, unsigned at)
{
    return (uint16_t)(block[at] | (block[at + 1] << 8));
}

/* _setIntr: INT 21h AH=35h (ES:BX the old vector) stored at the slot, then AH=25h with DS:DX = handler. */
static void set_vector(uint8_t vector, unsigned slot, uint16_t handler, uint8_t *saved)
{
    W1DosRegs get = {0};
    W1DosRegs set = {0};

    get.ax = (uint16_t)(0x3500u | vector);
    w1_interrupt(0x21, &get);
    saved[slot] = (uint8_t)get.bx;
    saved[slot + 1] = (uint8_t)(get.bx >> 8);
    saved[slot + 2] = (uint8_t)get.es;
    saved[slot + 3] = (uint8_t)(get.es >> 8);
    set.ax = (uint16_t)(0x2500u | vector);
    set.dx = handler;
    set.ds = CODE_SEGMENT;
    w1_interrupt(0x21, &set);
}

static void restore_vector(uint8_t vector, unsigned slot, const uint8_t *saved)
{
    W1DosRegs set = {0};

    set.ax = (uint16_t)(0x2500u | vector);
    set.dx = word_at(saved, slot);
    set.ds = word_at(saved, slot + 2);
    w1_interrupt(0x21, &set);
}

/* 368a:0043. Once (flag at ds:86fe): vector 09h, slot 0, handler 0020h. */
void w1_initKybdInt(uint8_t *installed, uint8_t *saved)
{
    if (installed[0] == 0) {
        installed[0] = 1;
        set_vector(0x09, 0, W1C_ADDR(0x0020, 0xf9d6), saved);
    }
}

/* 368a:0068. If installed: clear the flag, restore vector 09h from slot 0. */
void w1_rmKybdInt(uint8_t *installed, const uint8_t *saved)
{
    if (installed[0] != 0) {
        installed[0] = 0;
        restore_vector(0x09, 0, saved);
    }
}

/* 368a:008b. Once (flag at ds:86ff): vector 23h (Ctrl-C) into slot 4, then 1Bh (Ctrl-Break) into slot 8,
   both with handler 008ah. */
void w1_initBrkInt(uint8_t *installed, uint8_t *saved)
{
    if (installed[0] == 0) {
        installed[0] = 1;
        set_vector(0x23, 4, W1C_ADDR(0x008a, 0xfa40), saved);
        set_vector(0x1b, 8, W1C_ADDR(0x008a, 0xfa40), saved);
    }
}

/* 368a:00be. If installed: clear the flag, restore 23h from slot 4, then 1Bh from slot 8. */
void w1_rmBrkInt(uint8_t *installed, const uint8_t *saved)
{
    if (installed[0] != 0) {
        installed[0] = 0;
        restore_vector(0x23, 4, saved);
        restore_vector(0x1b, 8, saved);
    }
}

/* 368a:00f0. Once (flag at ds:8700): vector 24h into slot 12, handler 00edh. */
void w1_initErrInt(uint8_t *installed, uint8_t *saved)
{
    if (installed[0] == 0) {
        installed[0] = 1;
        set_vector(0x24, 12, W1C_ADDR(0x00ed, 0xfaa3), saved);
    }
}

/* 368a:0116. If installed: clear the flag, restore vector 24h from slot 12. */
void w1_rmErrInt(uint8_t *installed, const uint8_t *saved)
{
    if (installed[0] != 0) {
        installed[0] = 0;
        restore_vector(0x24, 12, saved);
    }
}
