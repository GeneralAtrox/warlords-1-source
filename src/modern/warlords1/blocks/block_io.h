#ifndef WARLORDS1_BLOCK_IO_H
#define WARLORDS1_BLOCK_IO_H
#include <stdint.h>

/* Port I/O and DOS/BIOS interrupts for block-form rebuilds. Where the original executes IN, OUT or INT, the
   rebuilt C calls w1_port_in, w1_port_out or w1_interrupt with the same port, value, width (1 or 2 bytes) and
   registers. In the compare DLL (W1C_COMPARE) these reach tools/check_io.py, which logs every call in order,
   answers reads from the spec's declared values and compares the log with the original's. W1DosRegs.data is
   the C pointer standing for DS:DX (a DOS buffer or file name). Game builds have no raw port or DOS access:
   the shim below ignores writes, answers reads with alternating 00h/FFh (so status polls such as a retrace
   wait finish) and fails every interrupt with carry set; game code reaches the hardware through the platform
   layer instead. */

typedef struct W1DosRegs {
    uint16_t ax, bx, cx, dx, si, di, ds, es, flags;
    void *data;
} W1DosRegs;

#define W1_FLAG_CARRY 0x0001u
#define W1_FLAG_ZERO 0x0040u

/* DOS memory. w1_dos_pointer(segment, offset) is the C address of the original's segment:offset when it lies in
   one of the checker's blocks (a segment from INT 21h AH=48h, the near heap, a declared global); segment 0
   stands for DGROUP, so w1_near_pointer follows a near pointer such as one the run-time's malloc returns.
   Game builds have no DOS memory: NULL. */
#define w1_near_pointer(offset) w1_dos_pointer(0u, (offset))

#ifdef W1C_COMPARE
extern void *(*w1c_pointer_fn)(uint16_t segment, uint16_t offset);
#define w1_dos_pointer(segment, offset) (*w1c_pointer_fn)((segment), (offset))
extern void (*w1c_port_out_fn)(uint16_t port, uint16_t value, int16_t width);
extern uint16_t (*w1c_port_in_fn)(uint16_t port, int16_t width);
extern void (*w1c_interrupt_fn)(uint8_t number, W1DosRegs *regs);
#define w1_port_out(port, value, width) (*w1c_port_out_fn)((port), (value), (width))
#define w1_port_in(port, width) (*w1c_port_in_fn)((port), (width))
#define w1_interrupt(number, regs) (*w1c_interrupt_fn)((number), (regs))
#else
static inline void *w1_dos_pointer(uint16_t segment, uint16_t offset)
{
    (void)segment;
    (void)offset;
    return 0;
}

static inline void w1_port_out(uint16_t port, uint16_t value, int16_t width)
{
    (void)port;
    (void)value;
    (void)width;
}

static inline uint16_t w1_port_in(uint16_t port, int16_t width)
{
    static uint16_t toggle;
    (void)port;
    toggle = (uint16_t)~toggle;
    return width == 1 ? (uint16_t)(toggle & 0xffu) : toggle;
}

static inline void w1_interrupt(uint8_t number, W1DosRegs *regs)
{
    (void)number;
    regs->flags |= W1_FLAG_CARRY;
}
#endif

#endif
