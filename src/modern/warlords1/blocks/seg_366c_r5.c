#include <stdint.h>

#include "block_io.h"

/* EGA register writes (segment 366c), each one word OUT. */

/* 366c:0036. Sequencer map mask 0Fh: all four planes writable. Returns the word written. */
uint16_t w1_enable_all_ega_write_planes(void)
{
    w1_port_out(0x3c4, 0x0f02, 2);
    return 0x0f02;
}

/* 366c:0043. Graphics controller index 5 (mode register) with the low byte of the argument. */
uint16_t w1_set_ega_graphics_mode_register(uint16_t mode)
{
    const uint16_t value = (uint16_t)(((uint16_t)(mode & 0xffu) << 8) | 0x05u);

    w1_port_out(0x3ce, value, 2);
    return value;
}
