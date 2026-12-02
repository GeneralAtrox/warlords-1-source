#ifndef WARLORDS1_BOARD_TEXT_H
#define WARLORDS1_BOARD_TEXT_H
#include "picture.h"

/* The game's regular fonts are 96 eight-pixel glyphs arranged 32 per row.
 * Draw from the separate font sheet into whole cells of the command panel. */
void w1_draw_board_text(W1Picture *screen, const W1Picture *font, unsigned style,
                        unsigned column, unsigned y, const char *text, unsigned cells);
#endif
