#ifndef WARLORDS1_FRONT_END_H
#define WARLORDS1_FRONT_END_H

#include "picture.h"
#include <stdint.h>

/* The original start-up screens, retail 2.10 1260:0004 and 26d5:0008.
 * The title is MAIN.PCK under game palette 3. The retail setup screen then
 * paints SETUP.PCK over both map windows under palette 0. The demo has no
 * setup screen and starts its fixed sides straight after the title. */
typedef enum { W1_FRONT_END_OFF, W1_FRONT_END_TITLE, W1_FRONT_END_SETUP } W1FrontEndStage;

enum W1FrontEndAction {
    W1_FRONT_END_NONE, W1_FRONT_END_REDRAW, W1_FRONT_END_SHOW_SETUP,
    W1_FRONT_END_START, W1_FRONT_END_LOAD
};

typedef struct {
    W1FrontEndStage stage;
    unsigned title_ticks;
    int have_saves, rating_shown;
    int16_t human[8], level[8];
    W1Picture setup;
    /* FANT.PCK and its glyph widths: the face of the original setup labels. */
    const W1Picture *fant;
    const uint8_t *widths;
} W1FrontEnd;

/* Start on the title. Without a setup picture (the demo) the title leads
 * straight to the game. The frame must already hold MAIN. */
int w1_front_end_open(W1FrontEnd *front, const char *setup_path, int have_saves);
void w1_front_end_close(W1FrontEnd *front);
/* Called about every 220 ms, the rate at which both frontends observe turns. */
enum W1FrontEndAction w1_front_end_tick(W1FrontEnd *front, W1Picture *frame, const W1Picture *font);
enum W1FrontEndAction w1_front_end_key(W1FrontEnd *front, W1Picture *frame, const W1Picture *font,
                                       unsigned key);
enum W1FrontEndAction w1_front_end_click(W1FrontEnd *front, W1Picture *frame, const W1Picture *font,
                                         int x, int y);
/* 26d5:0690 and the shared tail: the pressed button, the Start panel and "Please wait ...". */
void w1_front_end_draw_leaving(W1FrontEnd *front, W1Picture *frame, const W1Picture *font,
                               enum W1FrontEndAction action);

#endif
