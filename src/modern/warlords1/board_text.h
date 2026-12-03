#ifndef WARLORDS1_BOARD_TEXT_H
#define WARLORDS1_BOARD_TEXT_H
#include "picture.h"
#include "savegame.h"

/* The game's regular fonts are 96 eight-pixel glyphs arranged 32 per row.
 * Draw from the separate font sheet into whole cells of the command panel. */
void w1_draw_board_text(W1Picture *screen, const W1Picture *font, unsigned style,
                        unsigned column, unsigned y, const char *text, unsigned cells);
/* Render the regular eight-pixel font in a pixel-width field, as used by the save dialog. */
unsigned w1_draw_label_field(W1Picture *screen, const W1Picture *font, unsigned style,
                             unsigned x, unsigned y, const char *label, unsigned width,
                             unsigned background);
void w1_draw_save_slot_rows(W1Picture *screen, const W1Picture *font,
                            const W1SaveSlot slots[W1_SAVE_SLOT_COUNT], int selected, int vga,
                            unsigned left, unsigned top);
void w1_draw_fantasy_text(W1Picture *screen, const W1Picture *font, const uint8_t widths[96],
                          unsigned x, unsigned y, const char *text);
W1Rectangle w1_save_button_bounds(unsigned id, const uint8_t widths[96]);
void w1_draw_text_button(W1Picture *screen, const W1Picture *font, const uint8_t widths[96],
                         const W1Rectangle *button, const char *label, int enabled, int vga);
void w1_draw_save_button(W1Picture *screen, const W1Picture *font, const uint8_t widths[96],
                         unsigned id, int enabled, int vga, unsigned left, unsigned top);
#endif
