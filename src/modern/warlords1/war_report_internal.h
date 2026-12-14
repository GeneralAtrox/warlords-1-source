#ifndef WARLORDS1_WAR_REPORT_INTERNAL_H
#define WARLORDS1_WAR_REPORT_INTERNAL_H

#include "war_report.h"

/* Faction ink for EGA (row 0) and VGA (row 1). */
extern const uint8_t w1_report_colors[2][8];
/* Copy a rectangle of a planar picture to the screen picture. */
void w1_draw_report_picture(W1Picture *screen, const W1Picture *sprites, unsigned sx,
                            unsigned sy, unsigned width, unsigned height, unsigned x, unsigned y);

#endif
