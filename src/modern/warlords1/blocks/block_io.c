/* The compare DLL's side of blocks/block_io.h: tools/check_io.py sets these three hooks through w1c_io_hooks
   before each check, and w1_dos_pointer's through w1c_pointer_hook. Game builds compile nothing here. */
#include "block_io.h"

#ifdef W1C_COMPARE
void (*w1c_port_out_fn)(uint16_t port, uint16_t value, int16_t width);
uint16_t (*w1c_port_in_fn)(uint16_t port, int16_t width);
void (*w1c_interrupt_fn)(uint8_t number, W1DosRegs *regs);
void *(*w1c_pointer_fn)(uint16_t segment, uint16_t offset);

void w1c_pointer_hook(void *(*pointer_fn)(uint16_t, uint16_t))
{
    w1c_pointer_fn = pointer_fn;
}

void w1c_io_hooks(void (*out_fn)(uint16_t, uint16_t, int16_t), uint16_t (*in_fn)(uint16_t, int16_t),
                  void (*interrupt_fn)(uint8_t, W1DosRegs *))
{
    w1c_port_out_fn = out_fn;
    w1c_port_in_fn = in_fn;
    w1c_interrupt_fn = interrupt_fn;
}
#else
typedef int w1_block_io_unused;
#endif
