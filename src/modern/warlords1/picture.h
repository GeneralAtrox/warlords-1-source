#ifndef WARLORDS1_PICTURE_H
#define WARLORDS1_PICTURE_H

#include <stdint.h>
#include <stdio.h>

typedef struct {
    uint16_t width, height, stride;
    uint8_t *planes[4];
} W1Picture;

/* Initialize pictures to zero before their first use. A failed load leaves
 * the previous picture intact. All four planes have word-aligned rows. */
int w1_create_picture(W1Picture *picture, uint16_t width, uint16_t height);
void w1_release_picture(W1Picture *picture);
int w1_decode_picture_planes(FILE *stream, W1Picture *picture);
int w1_load_packed_picture(W1Picture *picture, const char *directory, const char *filename);
/* Load a byte-aligned region using one temporary source plane. */
int w1_load_packed_picture_region(W1Picture *picture, const char *filename,
                                 uint16_t x, uint16_t y, uint16_t width, uint16_t height);
/* Read the four plane pixels in the demo's Amiga-format scenery and sprites. */
int w1_load_ilbm_pixels(W1Picture *picture, const char *filename);

void w1_fill_rectangle(W1Picture *screen, unsigned x, unsigned y, unsigned width,
                       unsigned height, unsigned color);
void w1_draw_beveled_frame(W1Picture *screen, unsigned x, unsigned y, unsigned width,
                           unsigned height, unsigned top, unsigned bottom);

#endif
