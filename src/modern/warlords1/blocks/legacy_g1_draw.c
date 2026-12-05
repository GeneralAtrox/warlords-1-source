#include <stdint.h>
#include <string.h>

#include "block_hooks.h"
#include "block_io.h"
#include "graphics/palette.h"
#include "graphics/picture.h"
#include "inventory.h"

/* Block-form wrappers (see legacy_g1_state.c) for the modern picture, palette and item-list functions. */

W1C_CALLEE_HOOK(void, w1c_set_dac_l1, (uint16_t index, uint8_t red, uint8_t green, uint8_t blue))
W1C_CALLEE_HOOK(uint16_t, w1c_redraw_tile_l1, (int16_t x, int16_t y))
W1C_CALLEE_HOOK(uint16_t, w1c_refresh_panel_l1, (void))

static uint16_t word_of(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

/* 37bd:00e4. A picture descriptor in DGROUP: height +6, row words +8, four plane segments +10, plane count
   +0x18, flags +0x1a (bit 0: rows from `height` on continue in the descriptor at +0x1c). It drives the planar
   hardware (OUT 3CEh/3C4h) to select each plane, then ORs the addressed bit of every plane into the colour.
   The modern reader has four planes and one descriptor; the wrapper picks the descriptor and row. */
uint16_t w1b_read_picture_pixel(uint16_t unused, const uint8_t *picture, int16_t x, int16_t y, const uint8_t *shift)
{
    const uint8_t *desc = picture;
    unsigned row = (uint16_t)y, plane;
    unsigned count = picture[0x18];
    W1Picture pic;

    (void)unused;
    (void)shift;
    if ((picture[0x1a] & 1) && !(y < (int16_t)word_of(picture + 6))) {
        desc = (const uint8_t *)w1_near_pointer(word_of(picture + 0x1c));
        row = (uint16_t)(y - (int16_t)word_of(picture + 6));
    }
    memset(&pic, 0, sizeof pic);
    pic.stride = (uint16_t)(word_of(desc + 8) * 2u);
    for (plane = 0; plane < 4; ++plane) {
        pic.planes[plane] = (uint8_t *)w1_dos_pointer(word_of(desc + 10 + 2 * plane), 0);
    }
    for (plane = 0; plane < count; ++plane) {
        w1_port_out(0x3ce, (uint16_t)((plane << 8) | 4), 2);
        w1_port_out(0x3c4, (uint16_t)(((1u << plane) << 8) | 2), 2);
    }
    return (uint16_t)w1_read_picture_pixel(&pic, (unsigned)(uint16_t)x, row);
}

static void set_dac_color(void *display, unsigned index, W1VgaColor color)
{
    (void)display;
    W1C_CALL(w1c_set_dac_l1)((uint16_t)index, color.red, color.green, color.blue);
}

/* 1260:03d0. Palette sets of 16 colours: red words at ds:0940, green at ds:09c0, blue at ds:0a40 (the block
   starts at ds:0940); ds:8716 enables the DAC. Each colour goes to the original 1260:0442 (INT 10h AX=1010h). */
void w1b_apply_game_palette(uint16_t palette, const uint8_t *enabled, const uint8_t *tables)
{
    W1PaletteTables colors;
    unsigned set, color;

    memset(&colors, 0, sizeof colors);
    for (set = 0; set < 4; ++set) {
        for (color = 0; color < 16; ++color) {
            unsigned at = 2 * (set * 16 + color);

            colors.colors[set][color].red = (uint8_t)word_of(tables + at);
            colors.colors[set][color].green = (uint8_t)word_of(tables + 0x80 + at);
            colors.colors[set][color].blue = (uint8_t)word_of(tables + 0x100 + at);
        }
    }
    w1_apply_game_palette(&colors, palette, word_of(enabled) != 0, set_dac_color, NULL);
}

/* 2cad:0832. The listed row's item id is in the word list at ds:a97a; the item lies where the selected hero
   (the record the far pointer at ds:b2b6 points to) stands. The original then redraws that tile and the
   command panel (1a12:0412, 2d3c:00b8). */
void w1b_drop_listed_item(int16_t row, uint8_t *items, const uint8_t *ids, const uint8_t *hero_record)
{
    W1ItemRecord *item = (W1ItemRecord *)(items + sizeof(W1ItemRecord) * word_of(ids + 2 * (unsigned)row));

    w1_drop_listed_item(item, (const W1Army *)hero_record);
    W1C_CALL(w1c_redraw_tile_l1)(item->x, item->y);
    W1C_CALL(w1c_refresh_panel_l1)();
}
