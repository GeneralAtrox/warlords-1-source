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
unsigned w1_read_picture_pixel(const W1Picture *picture, unsigned x, unsigned y);
void w1_release_picture(W1Picture *picture);
int w1_decode_picture_planes(FILE *stream, W1Picture *picture);
/* The packed stream's bytes: read gives count bytes (nonzero on success); command_done, when set, runs after
 * every command as the original 12df:0039 refills its file window there. */
typedef struct {
    int (*read)(void *context, uint8_t *bytes, size_t count);
    void (*command_done)(void *context);
    void *context;
} W1PackedSource;
/* Decode four planes of size bytes each (12df:0039); 0 for a stream that would run outside a plane. */
int w1_decode_packed_planes(const W1PackedSource *source, uint8_t *const planes[4], size_t size);
int w1_load_packed_picture(W1Picture *picture, const char *directory, const char *filename);
/* Load a byte-aligned region using one temporary source plane. */
int w1_load_packed_picture_region(W1Picture *picture, const char *filename,
                                 uint16_t x, uint16_t y, uint16_t width, uint16_t height);
/* Read the four plane pixels in the demo's Amiga-format scenery and sprites. */
int w1_load_ilbm_pixels(W1Picture *picture, const char *filename);

typedef struct {
    int16_t x, y, width, height;
} W1Rectangle;

void w1_position_dialog(W1Rectangle *rect, int screen_width, int screen_height,
                        int width, int height, unsigned placement);

void w1_draw_dialog_border(W1Picture *screen, const W1Rectangle *client, int vga);

void w1_fill_rectangle(W1Picture *screen, unsigned x, unsigned y, unsigned width,
                       unsigned height, unsigned color);
void w1_draw_beveled_frame(W1Picture *screen, unsigned x, unsigned y, unsigned width,
                           unsigned height, unsigned top, unsigned bottom);

#endif
