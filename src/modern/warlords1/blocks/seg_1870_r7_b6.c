#include <stdint.h>
#include "block_edition.h"

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r7_g6.h"

/* Campaign bitmap fonts (segment 1870), round 7. */

/* 1870:000c. Initialise the eight bitmap font descriptors from the two font pictures: seven 24-pixel bands of
   picture 0456h (the band's top row from the table at 26c8h, 256 wide) into descriptors from b718h (24 bytes each;
   characters 32 to 127, cells 8 by 8, widths table 2608h), then the 54-pixel title font of picture 0474h (rows from
   0, cells 16 by 9, widths table 2668h) into b7c0h. Each takes its colour mapping word from the table at 25f8h
   when the display word at ds:8716 is zero, else from the table at 25e8h (the title's is the eighth word of the
   table: 2606h or 25f6h). `maps` is the block from 25e8h, `band_y` the block from 26c8h. */
void w1_initialize_campaign_bitmap_fonts(const uint8_t *mode, const uint8_t *maps, const uint8_t *band_y)
{
    const uint16_t table = w1b_word(mode, 0x8716u, 0x8716u) == 0 ? 0x25f8u : 0x25e8u;
    uint64_t rectangle;
    uint16_t band;

    for (band = 0; band < 7u; band++) {
        (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0, w1b_word(band_y, 0x26c8u, (uint16_t)(0x26c8u + 2u * band)),
                                                   0x100, 0x18);
        W1C_CALL(w1c_initialize_font_descriptor_g6)((uint16_t)(W1C_ADDR(0xb718u, 0xa946u) + 0x18u * band), W1C_ADDR(0x456, 0x0416), &rectangle, 0x20, 0x60, 8,
                                                    W1C_ADDR(0x2608, 0x1d02), 8, 0,
                                                    w1b_word(maps, 0x25e8u, (uint16_t)(table + 2u * band)));
    }
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0, 0, 0x100, 0x36);
    W1C_CALL(w1c_initialize_font_descriptor_g6)(W1C_ADDR(0xb7c0, 0xa9ee), W1C_ADDR(0x474, 0x434), &rectangle, 0x20, 0x60, 0x10, W1C_ADDR(0x2668, 0x1d62), 9, 0,
                                                w1b_word(maps, 0x25e8u, (uint16_t)(table + 14u)));
}
