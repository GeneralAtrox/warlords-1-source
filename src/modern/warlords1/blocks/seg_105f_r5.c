#include <stdint.h>

#include "block_io.h"
#include "hooks_r5g1.h"

/* 105f:03ea. After drawing, when the graphics flag word at ds:8712 is nonzero, restore the EGA graphics
   controller: bit mask register (index 8) to FFh and mode register (index 5) to 0. */
void w1_reset_ega_write_state(const uint8_t *graphics_flag)
{
    if ((graphics_flag[0] | graphics_flag[1]) != 0) {
        w1_port_out(0x3ce, 0x08, 1);
        w1_port_out(0x3cf, 0xff, 1);
        w1_port_out(0x3ce, 0x05, 1);
        w1_port_out(0x3cf, 0x00, 1);
    }
}

/* 105f:02ea. Draw an 8-row glyph into EGA video memory (A000:0000, `video`) in write mode 2 with all planes
   enabled: each row's font byte (or its complement when `invert` is nonzero) is the bit mask, and `color` is the
   value written. The font is the 8x8 ROM font at F000:FA6E, or the data-segment one at ds:013c when
   `use_ds_font` is nonzero. The row stride is 80 bytes for display modes 1 and 2, else 40; `mode` is the word
   the pointer at ds:8916 points to. */
void w1_draw_ega_bitmap_glyph(int16_t x, int16_t y, int16_t glyph, uint16_t color, int16_t invert,
                              int16_t use_ds_font, const uint8_t *mode, const uint8_t *ds_font,
                              const uint8_t *rom_font, uint8_t *video, const uint8_t *graphics_flag)
{
    uint16_t mode_word = (uint16_t)(mode[0] | ((uint16_t)mode[1] << 8));
    uint16_t stride = (mode_word == 1 || mode_word == 2) ? 0x50u : 0x28u;
    uint16_t offset = (uint16_t)((uint16_t)(stride * (uint16_t)y) * 8u + (uint16_t)x);
    const uint8_t *font = (use_ds_font == 0 ? rom_font : ds_font) + 8u * (uint16_t)glyph;
    int row;

    w1_port_out(0x3ce, 5, 1);
    w1_port_out(0x3cf, 2, 1);
    w1_port_out(0x3c4, 2, 1);
    w1_port_out(0x3c5, 0x0f, 1);
    w1_port_out(0x3ce, 8, 1);
    w1_port_out(0x3cf, 0xff, 1);
    video[offset] = 0;
    for (row = 0; row < 8; row++) {
        uint8_t mask = font[row];

        w1_port_out(0x3cf, invert == 0 ? mask : (uint8_t)(mask ^ 0xffu), 1);
        video[offset] = (uint8_t)color;
        offset = (uint16_t)(offset + stride);
    }
    w1_reset_ega_write_state(graphics_flag);
}
