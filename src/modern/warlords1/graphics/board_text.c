#include "board_text.h"
#include <string.h>

void w1_draw_board_text(W1Picture *screen, const W1Picture *font, unsigned style,
                        unsigned column, unsigned y, const char *text, unsigned cells)
{
    if (style >= 5 || screen->height < 8 || y > (unsigned)screen->height - 8 || column >= (unsigned)(screen->width / 8))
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

void w1_draw_fantasy_text(W1Picture *screen, const W1Picture *font, const uint8_t widths[96],
                              unsigned x, unsigned y, const char *s)
{
    if (!font || font->width!=256 || font->height!=54 || y+9>screen->height) return;
    while (*s) {
        unsigned c = (unsigned char)*s++;
        unsigned g = c>=32 && c<128 ? c-32 : 0;
        unsigned w = widths[g];
        if (w>16 || x+w>screen->width) return;
        unsigned sx = (g%16)*16, sy = (g/16)*9;
        for (unsigned p=0;p<4;++p)
            for (unsigned j=0;j<9;++j) {
                const uint8_t *src=font->planes[p]+(sy+j)*font->stride;
                uint8_t *dst=screen->planes[p]+(y+j)*screen->stride;
                for (unsigned i=0;i<w;++i) {
                    unsigned bit=x+i;
                    uint8_t mask=(uint8_t)(0x80u>>(bit%8));
                    if (src[(sx+i)/8] & (0x80u>>((sx+i)%8))) dst[bit/8] |= mask;
                    else dst[bit/8] &= (uint8_t)~mask;
                }
            }
        x+=w;
    }
}

static const char *save_button_label(unsigned id)
{
    static const char *const labels[] = {" Cancel ", " Save ", " Load ", " Name ",
                                         " 1 ", " 2 ", " 3 ", " 4 ", " 5 ", " 6 ", " 7 ", " 8 "};
    return labels[id - 32];
}

W1Rectangle w1_save_button_bounds(unsigned id, const uint8_t widths[96])
{
    W1Rectangle button = {0};
    if (id < 32 || id > 43) return button;
    button.x = id == 32 ? 320 : id == 35 ? 95 : id >= 40 ? 210 : 20;
    button.y = id < 36 ? 5 : 25 + 20 * ((id - 36) % 4);
    button.height = 13;
    button.width = 4;
    const char *label = save_button_label(id);
    while (*label) button.width += widths[(unsigned char)*label++ - 32];
    return button;
}

void w1_draw_save_button(W1Picture *screen, const W1Picture *font, const uint8_t widths[96],
                         unsigned id, int enabled, int vga, unsigned left, unsigned top)
{
    W1Rectangle button = w1_save_button_bounds(id, widths);
    if (!button.width) return;
    button.x = (int16_t)(button.x + left);
    button.y = (int16_t)(button.y + top);
    w1_draw_text_button(screen, font, widths, &button, save_button_label(id), enabled, vga);
}

void w1_draw_text_button(W1Picture *screen, const W1Picture *font, const uint8_t widths[96],
                         const W1Rectangle *button, const char *label, int enabled, int vga)
{
    unsigned x = button->x, y = button->y;
    unsigned light = vga ? 2 : 15, dark = vga ? 5 : 8;
    w1_fill_rectangle(screen, x, y, button->width, button->height, vga ? 3 : 7);
    w1_draw_beveled_frame(screen, x, y, button->width, button->height,
                          enabled ? light : dark, enabled ? dark : light);
    w1_draw_fantasy_text(screen, font, widths, x+2, y+2, label);
}
