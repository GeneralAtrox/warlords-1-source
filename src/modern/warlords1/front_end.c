#include "front_end.h"
#include "board_text.h"
#include <stdio.h>
#include <string.h>

enum { TITLE_TICKS = 9 }; /* About two seconds, the original's horn plus picture loading. */

static const char *const control_labels[] = {"Human", "Knight", "Baron", "Lord", "Warlord"};
static const int16_t marker_x[] = {464, 464, 496, 496, 528}; /* DS:0x3F00 and 0x3EF0 */
static const int16_t marker_y[] = {161, 177, 161, 177, 161}; /* DS:0x3F02 and 0x3EF8 */
static const int rating_step[] = {5, 8, 11, 14};               /* DS:0x3F34 */
static const W1Rectangle start_button = {216, 137, 108, 18};
static const W1Rectangle load_button = {48, 137, 108, 18};

static void put_pixel(W1Picture *picture, unsigned x, unsigned y, unsigned color)
{
    size_t index = (size_t)y * picture->stride + x / 8;
    uint8_t bit = (uint8_t)(0x80u >> (x & 7));
    for (unsigned plane = 0; plane < 4; ++plane) {
        if (color & (1u << plane)) picture->planes[plane][index] |= bit;
        else picture->planes[plane][index] &= (uint8_t)~bit;
    }
}

static void blit(const W1Picture *source, int sx, int sy, int width, int height,
                 W1Picture *frame, int dx, int dy)
{
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            put_pixel(frame, (unsigned)(dx + x), (unsigned)(dy + y),
                      w1_read_picture_pixel(source, (unsigned)(sx + x), (unsigned)(sy + y)));
}

/* 3587:020E with the FANT face: the glyph cells carry their own grey
 * background (colour 3), and the rest of the field is cleared to it. */
static const W1FrontEnd *text_face;

static void draw_field(W1Picture *frame, const W1Picture *font, unsigned x, unsigned y,
                       const char *text, unsigned width)
{
    if (text_face && text_face->fant && text_face->fant->height) {
        w1_fill_rectangle(frame, x, y, width, 9, 3);
        w1_draw_fantasy_text(frame, text_face->fant, text_face->widths, x, y, text);
        return;
    }
    if (!font || !font->height) return;
    unsigned background = w1_read_picture_pixel(frame, x + width - 1, y);
    w1_draw_label_field(frame, font, 0, x, y, text, width + 8, background);
}

static int inside(const W1Rectangle *r, int x, int y)
{
    return x >= r->x && x < r->x + r->width && y >= r->y && y < r->y + r->height;
}

/* 26d5:03D4: the control marker and its label for one side. */
static void draw_row(W1FrontEnd *front, W1Picture *frame, const W1Picture *font, int side)
{
    text_face = front;
    int state = front->human[side] ? 0 : 1 + front->level[side];
    int y = 13 + 15 * side;
    blit(&front->setup, marker_x[state], marker_y[state], 32, 15, frame, 176, y);
    draw_field(frame, font, 224, (unsigned)y + 4, control_labels[state], 96);
}

static void draw_rating(W1FrontEnd *front, W1Picture *frame, const W1Picture *font)
{
    text_face = front;
    char text[32];
    int rating = 0;
    for (int i = 0; i < 8; ++i)
        if (!front->human[i]) rating += rating_step[front->level[i]];
    if (rating > 97) rating = 100;
    snprintf(text, sizeof text, "Difficulty Rating %d%%", rating);
    draw_field(frame, font, 240, 178, text, 256);
}

static void draw_setup(W1FrontEnd *front, W1Picture *frame, const W1Picture *font)
{
    text_face = front;
    static const char *const keys[] = {"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8"};
    w1_fill_rectangle(frame, 8, 5, 360, 160, 0);
    w1_fill_rectangle(frame, 408, 5, 224, 160, 0);
    blit(&front->setup, 0, 0, 360, 160, frame, 8, 5);
    blit(&front->setup, 360, 0, 216, 157, frame, 412, 7);
    if (front->have_saves) blit(&front->setup, 528, 178, 109, 18, frame, 48, 137);
    for (int i = 0; i < 8; ++i) {
        front->human[i] = 1;
        front->level[i] = 0;
        draw_row(front, frame, font, i);
        draw_field(frame, font, 324, 17 + 15u * i, keys[i], 16);
    }
    front->rating_shown = 0;
}

int w1_front_end_open(W1FrontEnd *front, const char *setup_path, int have_saves)
{
    memset(front, 0, sizeof *front);
    if (setup_path && (!w1_load_packed_picture(&front->setup, "", setup_path) ||
                       front->setup.width != 640 || front->setup.height < 196)) {
        w1_release_picture(&front->setup);
        return 0;
    }
    front->have_saves = have_saves;
    front->stage = W1_FRONT_END_TITLE;
    return 1;
}

void w1_front_end_close(W1FrontEnd *front)
{
    w1_release_picture(&front->setup);
    front->stage = W1_FRONT_END_OFF;
}

enum W1FrontEndAction w1_front_end_tick(W1FrontEnd *front, W1Picture *frame, const W1Picture *font)
{
    if (front->stage != W1_FRONT_END_TITLE || ++front->title_ticks < TITLE_TICKS)
        return W1_FRONT_END_NONE;
    if (!front->setup.height) return W1_FRONT_END_START;
    front->stage = W1_FRONT_END_SETUP;
    draw_setup(front, frame, font);
    return W1_FRONT_END_SHOW_SETUP;
}

/* 26d5:030C: Human, Knight, Baron, Lord, Warlord, then Human again. */
static enum W1FrontEndAction cycle_row(W1FrontEnd *front, W1Picture *frame, const W1Picture *font, int side)
{
    if (front->human[side]) {
        front->human[side] = 0;
        front->level[side] = 0;
    } else if (front->level[side] == 3) {
        front->level[side] = 0;
        front->human[side] = 1;
    } else {
        ++front->level[side];
    }
    draw_row(front, frame, font, side);
    draw_rating(front, frame, font);
    front->rating_shown = 1;
    return W1_FRONT_END_REDRAW;
}

enum W1FrontEndAction w1_front_end_key(W1FrontEnd *front, W1Picture *frame, const W1Picture *font,
                                       unsigned key)
{
    if (front->stage != W1_FRONT_END_SETUP) return W1_FRONT_END_NONE;
    if (key >= 0x13b && key <= 0x142) return cycle_row(front, frame, font, (int)(key - 0x13b));
    if (key == 's' || key == 'S') return W1_FRONT_END_START;
    if ((key == 'l' || key == 'L') && front->have_saves) return W1_FRONT_END_LOAD;
    return W1_FRONT_END_NONE;
}

enum W1FrontEndAction w1_front_end_click(W1FrontEnd *front, W1Picture *frame, const W1Picture *font,
                                         int x, int y)
{
    if (front->stage != W1_FRONT_END_SETUP) return W1_FRONT_END_NONE;
    if (inside(&start_button, x, y)) return W1_FRONT_END_START;
    if (front->have_saves && inside(&load_button, x, y)) return W1_FRONT_END_LOAD;
    for (int i = 0; i < 8; ++i) {
        W1Rectangle row = {30, 0, 314, 15};
        row.y = (int16_t)(13 + 15 * i);
        if (inside(&row, x, y)) return cycle_row(front, frame, font, i);
    }
    return W1_FRONT_END_NONE;
}

void w1_front_end_draw_leaving(W1FrontEnd *front, W1Picture *frame, const W1Picture *font,
                               enum W1FrontEndAction action)
{
    text_face = front;
    if (front->stage == W1_FRONT_END_SETUP) {
        if (action == W1_FRONT_END_START) {
            blit(&front->setup, 352, 160, 108, 18, frame, start_button.x, start_button.y);
            w1_fill_rectangle(frame, 408, 5, 224, 160, 0);
            blit(&front->setup, 0, 162, 64, 38, frame, 472, 12);    /* Let */
            blit(&front->setup, 64, 162, 64, 38, frame, 472, 46);   /* the */
            blit(&front->setup, 136, 162, 88, 38, frame, 468, 80);  /* War */
            blit(&front->setup, 224, 162, 120, 38, frame, 464, 118); /* Begin... */
        } else {
            blit(&front->setup, 352, 178, 108, 18, frame, load_button.x, load_button.y);
        }
    }
    draw_field(frame, font, 240, 178, "", 256);
    draw_field(frame, font, 264, 178, "Please wait ...", 120);
}
