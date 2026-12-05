#include <stdint.h>

/* 39d7:0078. The sound code's read of the interrupt module's byte at DGROUP 0x89f3. */
uint8_t w1_read_interrupt_module_byte(const uint8_t *module_byte)
{
    return module_byte[0];
}
