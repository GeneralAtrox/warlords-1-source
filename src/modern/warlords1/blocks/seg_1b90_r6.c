#include <stdint.h>
#include "block_edition.h"

#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"
#include "hooks_r6_g2.h"

void w1_allow_picture_video_memory(uint8_t *picture, const uint8_t *video_enabled);

/* Strategic focus marker (segment 1b90). The marker is a 19 by 9 sprite (picture 3fch, mask 41ah, source
   rectangle at (96, 128)); picture 340ch holds the 32 by 9 background saved beneath it. `focus` is the DGROUP
   block from 0xae26 (the focus words ae26 and ae28, then the marker size words ae2a and ae2c). */

/* The sprite's source rectangle and its draw: set_rectangle_bounds (3435:0020) then 34ef:00ac at (x, y). */
static void draw_marker_sprite(uint16_t x, uint16_t y)
{
    uint64_t rectangle;

    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0x60, 0x80, 0x13, 9);
    W1C_CALL(w1c_draw_masked_sprite_g2)(W1C_ARMIES, &rectangle, (int16_t)x, (int16_t)y, W1C_ARMY_MASK, 0x60, 0x80);
}

/* 1b90:0cdc. Save the 32 by 9 background under the marker (the screen 880eh to picture 340ch, x with the low
   three bits cleared, y = ae28 + 7), then draw the marker at x = ae26 * 2 + 19bh. Returns 1. */
int16_t w1_draw_strategic_focus_marker(const uint8_t *focus)
{
    uint16_t x = (uint16_t)(w1b_word(focus, 0xae26u, 0xae26u) * 2u + 0x19bu);
    uint16_t y = (uint16_t)(w1b_word(focus, 0xae26u, 0xae28u) + 7u);

    W1C_CALL(w1c_blit_g2)(W1C_SCREEN, (uint16_t)(x & 0xfff8u), y, 0x20, 9, W1C_MARKER_BACKUP, 0, 0);
    draw_marker_sprite(x, y);
    return 1;
}

/* 1b90:0a1c. Allow picture 340ch video memory (when the set-up word ds:8712 allows), allocate it 19 by 9
   (a failure ends the game through the run-time's error exit with message 3744h), put the focus at (56, 137)
   with the marker size 19 by 9, then save the background and draw the marker as 0cdc does. Returns 1. */
int16_t w1_initialize_strategic_focus_marker(uint8_t *focus, uint8_t *background, const uint8_t *video_enabled)
{
    w1_allow_picture_video_memory(background, video_enabled);
    if (W1C_CALL(w1c_allocate_planar_picture_g2)(background, 0x13, 9) == 0) {
        W1C_CALL(w1c_fatal_error_g2)(W1C_ADDR(0x3744, 0x2dd6));
    }
    w1b_put(focus, 0xae26u, 0xae26u, 0x38);
    w1b_put(focus, 0xae26u, 0xae28u, 0x89);
    w1b_put(focus, 0xae26u, 0xae2au, 0x13);
    w1b_put(focus, 0xae26u, 0xae2cu, 9);
    return w1_draw_strategic_focus_marker(focus);
}
