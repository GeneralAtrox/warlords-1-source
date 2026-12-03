#include "board_text.h"
#include <string.h>

void w1_draw_board_text(W1Picture *screen, const W1Picture *font, unsigned style,
                        unsigned column, unsigned y, const char *text, unsigned cells)
{
    if (style >= 5 || screen->height < 8 || y > (unsigned)screen->height - 8 || column >= screen->width / 8)
        return;
    if (cells > screen->width / 8 - column)
        cells = screen->width / 8 - column;
    unsigned i = 0;
    for (; i < cells && *text; ++i) {
        unsigned c = (unsigned char)*text++;
        unsigned glyph = c >= 32 && c < 128 ? c - 32 : 0;
        size_t source = (style * 24 + glyph / 32 * 8) * font->stride + glyph % 32;
        size_t target = y * screen->stride + column + i;
        for (unsigned row = 0; row < 8; ++row) {
            for (unsigned p = 0; p < 4; ++p)
                screen->planes[p][target] = font->planes[p][source];
            source += font->stride;
            target += screen->stride;
        }
    }
    if (i < cells) {
        /* Each remaining cell uses the same space glyph. Its eight rows
         * and four color planes can differ, so fill each one separately. */
        for (unsigned row = 0; row < 8; ++row) {
            size_t source = (style * 24 + row) * font->stride;
            size_t target = (y + row) * screen->stride + column + i;
            for (unsigned plane = 0; plane < 4; ++plane)
                memset(screen->planes[plane] + target, font->planes[plane][source], cells - i);
        }
    }
}

unsigned w1_draw_label_field(W1Picture *screen, const W1Picture *font, unsigned style,
                             unsigned x, unsigned y, const char *label, unsigned width,
                             unsigned background)
{
    if (style >= 5 || font->width != 256 || font->height < (style + 1) * 24 ||
        x > screen->width || width > screen->width - x ||
        screen->height < 8 || y > (unsigned)screen->height - 8)
        return x;
    while (*label) {
        /* The DOS renderer stops before any glyph that reaches the field boundary. */
        if (width <= 8) return x;
        unsigned c = (unsigned char)*label++;
        unsigned glyph = c >= 32 && c < 128 ? c - 32 : 0;
        unsigned shift = x % 8;
        for (unsigned plane = 0; plane < 4; ++plane) {
            const uint8_t *src = font->planes[plane] +
                (style * 24 + glyph / 32 * 8) * font->stride + glyph % 32;
            uint8_t *dst = screen->planes[plane] + y * screen->stride + x / 8;
            for (unsigned row = 0; row < 8; ++row) {
                uint8_t bits = *src;
                dst[0] = (dst[0] & ~(0xffu >> shift)) | (bits >> shift);
                if (shift)
                    dst[1] = (dst[1] & (0xffu >> shift)) | (bits << (8 - shift));
                src += font->stride;
                dst += screen->stride;
            }
        }
        x += 8;
        width -= 8;
    }
    w1_fill_rectangle(screen, x, y, width, 8, background);
    return x + width;
}

void w1_draw_save_slot_rows(W1Picture *screen, const W1Picture *font,
                            const W1SaveSlot slots[W1_SAVE_SLOT_COUNT], int selected, int vga,
                            unsigned left, unsigned top)
{
    for (int index = 0; index < W1_SAVE_SLOT_COUNT; ++index) {
        unsigned x = left + (index < 4 ? 67 : 258);
        unsigned y = top + 26 + 20 * (index % 4);
        w1_draw_beveled_frame(screen, x, y, 125, 11, vga ? 5 : 8, vga ? 2 : 15);
        w1_draw_label_field(screen, font, index == selected ? 0 : 1, x + 3, y + 2,
                            slots[index].label, 121, vga ? 3 : 7);
    }
}
