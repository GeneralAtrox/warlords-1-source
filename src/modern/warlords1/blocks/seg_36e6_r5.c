#include <stdint.h>

#include "block_io.h"

/* DOS mouse driver (INT 33h), BIOS clock (INT 1Ah) and BIOS video (INT 10h) wrappers of segments 36b9, 36e6
   and 3947. Each loads the registers its original loads and leaves the others as the caller had them (not
   logged: the specs log only the loaded registers). */

/* 36e6:0008: clear the two mouse state words at DGROUP 8746h and 8748h, then reset the driver (AX=0). */
void w1_initialize_dos_mouse(uint8_t *mouse_words)
{
    W1DosRegs regs = {0};

    mouse_words[0] = 0;
    mouse_words[1] = 0;
    mouse_words[2] = 0;
    mouse_words[3] = 0;
    regs.ax = 0x0000;
    w1_interrupt(0x33, &regs);
}

/* 36e6:0014: AX=3 (position and buttons). Stores CX shifted right arithmetically by the byte at DGROUP d1c4h
   (count masked to 5 bits) through `x`, DX through `y`, returns BX (the buttons). */
uint16_t w1_read_dos_mouse_state(uint8_t *x, uint8_t *y, const uint8_t *shift)
{
    W1DosRegs regs = {0};
    unsigned count;
    int32_t scaled;

    regs.ax = 0x0003;
    w1_interrupt(0x33, &regs);
    count = *shift & 0x1fu;
    scaled = (int32_t)(int16_t)regs.cx >> count;
    x[0] = (uint8_t)scaled;
    x[1] = (uint8_t)((uint32_t)scaled >> 8);
    y[0] = (uint8_t)regs.dx;
    y[1] = (uint8_t)(regs.dx >> 8);
    return regs.bx;
}

/* 36e6:0034: AX=0Fh (mouse mickey ratio), CX and DX from the arguments. */
void w1_set_dos_mouse_mickey_ratio(uint16_t horizontal, uint16_t vertical)
{
    W1DosRegs regs = {0};

    regs.ax = 0x000f;
    regs.cx = horizontal;
    regs.dx = vertical;
    w1_interrupt(0x33, &regs);
}

/* 36e6:0044: AX=4 (set cursor position), CX=x, DX=y. */
void w1_set_dos_mouse_position(uint16_t x, uint16_t y)
{
    W1DosRegs regs = {0};

    regs.ax = 0x0004;
    regs.cx = x;
    regs.dx = y;
    w1_interrupt(0x33, &regs);
}

/* 36e6:0054: AX=7 (horizontal range) with CX=min_x, DX=max_x, then AX=8 (vertical range) with CX=min_y,
   DX=max_y. The stack order is min_x, min_y, max_x, max_y. */
void w1_set_dos_mouse_range(uint16_t min_x, uint16_t min_y, uint16_t max_x, uint16_t max_y)
{
    W1DosRegs regs = {0};

    regs.ax = 0x0007;
    regs.cx = min_x;
    regs.dx = max_x;
    w1_interrupt(0x33, &regs);
    regs.ax = 0x0008;
    regs.cx = min_y;
    regs.dx = max_y;
    w1_interrupt(0x33, &regs);
}

/* 36e6:006f: AX=2 (hide cursor) when the argument is zero, else AX=1 (show cursor). */
void w1_show_dos_mouse_cursor(uint16_t show)
{
    W1DosRegs regs = {0};

    regs.ax = show == 0 ? 0x0002 : 0x0001;
    w1_interrupt(0x33, &regs);
}

/* 36e6:0084: AX=9 (graphics cursor), CX and DX from the first two arguments and ES from the third. */
void w1_define_dos_mouse_cursor(uint16_t cx, uint16_t dx, uint16_t es)
{
    W1DosRegs regs = {0};

    regs.ax = 0x0009;
    regs.cx = cx;
    regs.dx = dx;
    regs.es = es;
    w1_interrupt(0x33, &regs);
}

/* 36b9:001f: BIOS clock read (INT 1Ah, AH=0). Returns CX:DX; when `destination` is not null stores DX then CX
   there. */
uint32_t w1_read_bios_tick_count(uint16_t *destination)
{
    W1DosRegs regs = {0};

    regs.ax = 0x0000;
    w1_interrupt(0x1a, &regs);
    if (destination != 0) {
        destination[0] = regs.dx;
        destination[1] = regs.cx;
    }
    return ((uint32_t)regs.cx << 16) | regs.dx;
}

/* 36b9:003c: INT 10h AH=0Bh AL=0 (background colour), BH=1, BL=the argument's low byte. */
void w1_set_video_palette_colour(uint16_t colour)
{
    W1DosRegs regs = {0};

    regs.ax = 0x0b00;
    regs.bx = (uint16_t)(0x0100u | (colour & 0xffu));
    w1_interrupt(0x10, &regs);
}

/* 36b9:0060: as 36b9:003c with BH=0. */
void w1_set_video_background_colour(uint16_t colour)
{
    W1DosRegs regs = {0};

    regs.ax = 0x0b00;
    regs.bx = (uint16_t)(colour & 0xffu);
    w1_interrupt(0x10, &regs);
}

/* 36b9:004e: INT 10h AX=1001h (set overscan register), BH=the argument's low byte, BL=0. */
void w1_set_video_overscan_colour(uint16_t colour)
{
    W1DosRegs regs = {0};

    regs.ax = 0x1001;
    regs.bx = (uint16_t)((colour & 0xffu) << 8);
    w1_interrupt(0x10, &regs);
}

/* 3947:0008: INT 10h AH=0 (set video mode), AL=the argument's low byte. */
void w1_set_video_mode(uint16_t mode)
{
    W1DosRegs regs = {0};

    regs.ax = (uint16_t)(mode & 0xffu);
    w1_interrupt(0x10, &regs);
}

/* 36b9:001f with no destination (the original's null-pointer branch). */
uint32_t w1_read_bios_tick_count_without_destination(void)
{
    return w1_read_bios_tick_count(0);
}
