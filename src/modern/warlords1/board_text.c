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
