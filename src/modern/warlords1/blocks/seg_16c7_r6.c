#include <stdint.h>
#include "block_edition.h"

#include "block_words.h"
#include "hooks_r5_g2.h"
#include "hooks_r6_g2.h"

int16_t w1_erase_strategic_focus_marker(const uint8_t *focus);
int16_t w1_draw_strategic_focus_marker(const uint8_t *focus);

/* Strategic overview map (segment 16c7). Picture 32ah holds the plain terrain, 50ah the prepared view (224 by
   160); it is shown on the screen picture 880eh at (408, 5). `focus` is the DGROUP block from 0xae26. */

static void present_view(void)
{
    W1C_CALL(w1c_blit_g2)(W1C_TACTICAL, 0, 0, 0xe0, 0xa0, W1C_SCREEN, 0x198, 5);
}

/* 16c7:0150. Rebuild the overview. With the city layer wanted (`cities`) and already drawn (the cache word at
   ds:2490 nonzero) and no `force`, return 0 at once. Otherwise hide the board pointer, erase the focus marker,
   copy the terrain picture to the view, draw the city layer on it (cache word 1) or not (cache word 0),
   present the view, draw the marker and restore the pointer. Returns 1. */
int16_t w1_redraw_strategic_map(int16_t cities, int16_t force, uint8_t *cached, const uint8_t *focus)
{
    int already = (cached[0] | cached[1]) != 0;

    if (cities != 0 && already && force == 0) {
        return 0;
    }
    W1C_CALL(w1c_hide_pointer_g2)();
    (void)w1_erase_strategic_focus_marker(focus);
    W1C_CALL(w1c_blit_g2)(W1C_STRATEGIC, 0, 0, 0xe0, 0xa0, W1C_TACTICAL, 0, 0);
    if (cities == 0) {
        cached[0] = 0;
        cached[1] = 0;
    } else {
        (void)W1C_CALL(w1c_draw_strategic_cities_g2)();
        cached[0] = 1;
        cached[1] = 0;
    }
    present_view();
    (void)w1_draw_strategic_focus_marker(focus);
    W1C_CALL(w1c_restore_pointer_g2)();
    return 1;
}

/* 16c7:01ec. Present the prepared view as it is: erase the focus marker, copy picture 50ah to the screen at
   (408, 5), draw the marker. Returns 1. */
int16_t w1_present_strategic_map_buffer(const uint8_t *focus)
{
    (void)w1_erase_strategic_focus_marker(focus);
    present_view();
    (void)w1_draw_strategic_focus_marker(focus);
    return 1;
}
