#include <stdint.h>
#include "block_edition.h"

#include "block_io.h"
#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5g1.h"
#include "hooks_r5_g2.h"
#include "hooks_r6_g2.h"
#include "hooks_r6_g3.h"
#include "hooks_r7_g4.h"
#include "hooks_r7_g8.h"
#include "hooks_r8d.h"

/* Board pointer set-up (segment 17f0). `state` is the block of the pointer words from ds:24a4: position at 24a8
   and 24aa, hide depth 24b0, mouse flag 24b4, saved-background picture 24b6, image width and height 24d4 and
   24d6, shifted-pictures strip 24d8, scratch strip 24f6, mask 2514, ready flag 2532, saved size 2534/2536, last
   shape 2538..253e, key 2540, mask-built flag 2542, video-memory flag 2544. The blits (ds:a6b0) are pinned
   to original code. */

#define BASE 0x24a4u
#define WORD(at) w1b_word(state, BASE, (at))
#define PUT(at, v) w1b_put(state, BASE, (at), (v))
#define PICTURE(at) (state + ((at) - BASE))

/* 17f0:028a. Build the eight pre-shifted copies and the mask of the pointer picture `cursor` (x, y, width,
   height words of its source rectangle in the picture at ds:9efc, near address `cursor_offset`): put back the
   old background when the pointer is shown, store the new size (width + 14 rounded down to 8, height), set up
   the mouse driver when present, make the strip (every copy of the source blitted 8 columns further, then the
   mask through 17f0:0662, the strip copied to 24d8 and its planes released), remember the rectangle, clamp
   the position to the screen record (word at ds:8916) and tell the driver; when the pointer is shown save
   the background and draw it. */
void w1_build_shifted_board_cursor(const uint8_t *cursor, uint16_t cursor_offset, uint8_t *state,
                                   const uint8_t *source_word, const uint8_t *screen_word, const uint8_t *screen)
{
    const uint16_t width = w1b_word(cursor, 0, 4);
    const uint16_t height = w1b_word(cursor, 0, 6);
    uint16_t x;
    uint16_t y;
    int16_t i;

    if (WORD(0x2532) != 0 && WORD(0x24b0) == 0) {
        W1C_CALL(w1c_pin_blit8_g1)(W1C_ADDR(0x24b6, 0x1bb0), 0, 0, (int16_t)WORD(0x2534), (int16_t)WORD(0x2536), W1C_SCREEN,
                                   (int16_t)(WORD(0x24a8) & 0xfff8u), (int16_t)WORD(0x24aa));
    }
    PUT(0x2534, (uint16_t)((width + 0xeu) & 0xfff8u));
    PUT(0x2536, height);
    if (WORD(0x24b4) != 0) {
        W1C_CALL(w1c_configure_pointer_motion_g13)(cursor_offset);
    }
    if (W1C_CALL(w1c_allocate_planar_picture_g2)(PICTURE(0x24f6), (uint16_t)(WORD(0x24d4) * 8u + 0x40u),
                                                 WORD(0x24d6)) == 0) {
        W1C_CALL(w1c_fatal_error_g2)(W1C_ADDR(0x259f, 0x1c99));
    }
    W1C_CALL(w1c_prepare_picture_g8)(W1C_ADDR(0x24f6, 0x1bf0), WORD(0x2540));
    for (i = 0; i < 8; ++i) {
        W1C_CALL(w1c_pin_blit8_g1)((int16_t)w1b_word(source_word, 0x9efc, 0x9efc), (int16_t)w1b_word(cursor, 0, 0),
                                   (int16_t)w1b_word(cursor, 0, 2), (int16_t)width, (int16_t)height, W1C_ADDR(0x24f6, 0x1bf0),
                                   (int16_t)((uint16_t)(i * (WORD(0x24d4) + 8)) + (uint16_t)i), 0);
    }
    W1C_CALL(w1c_build_planar_picture_mask_g4)(W1C_ADDR(0x2542, 0x1c3c), W1C_ADDR(0x24f6, 0x1bf0), W1C_ADDR(0x2514, 0x1c0e), WORD(0x2540));
    W1C_CALL(w1c_pin_blit8_g1)(W1C_ADDR(0x24f6, 0x1bf0), 0, 0, (int16_t)(WORD(0x24d4) * 8u + 0x40u), (int16_t)WORD(0x24d6), W1C_ADDR(0x24d8, 0x1bd2), 0,
                               0);
    (void)W1C_CALL(w1c_release_planes_word_g4)(W1C_ADDR(0x24f6, 0x1bf0));
    PUT(0x2532, 1);
    PUT(0x2538, w1b_word(cursor, 0, 0));
    PUT(0x253a, w1b_word(cursor, 0, 2));
    PUT(0x253c, width);
    PUT(0x253e, height);
    W1C_CALL(w1c_read_pointer_xy_g13)(W1C_ADDR(0x24a8, 0x1ba2), W1C_ADDR(0x24aa, 0x1ba4));
    {
        const uint16_t record = w1b_word(screen_word, 0x8916, 0x8916);
        const uint16_t limit_x = w1b_word(screen, W1C_ADDR(0x8846, 0x7d0c), (uint16_t)(record + 4u));
        const uint16_t limit_y = w1b_word(screen, W1C_ADDR(0x8846, 0x7d0c), (uint16_t)(record + 6u));

        if (limit_x < (uint16_t)(width + WORD(0x24a8))) {
            PUT(0x24a8, (uint16_t)(limit_x - width));
        }
        if (limit_y < (uint16_t)(height + WORD(0x24aa))) {
            PUT(0x24aa, (uint16_t)(limit_y - height));
        }
    }
    x = WORD(0x24a8);
    y = WORD(0x24aa);
    W1C_CALL(w1c_mouse_position_g1)((int16_t)x, (int16_t)y);
    if (WORD(0x24b0) == 0) {
        W1C_CALL(w1c_pin_blit8_g1)(W1C_SCREEN, (int16_t)(WORD(0x24a8) & 0xfff8u), (int16_t)WORD(0x24aa),
                                   (int16_t)WORD(0x2534), (int16_t)WORD(0x2536), W1C_ADDR(0x24b6, 0x1bb0), 0, 0);
        W1C_CALL(w1c_draw_pointer_g1)(WORD(0x24a8), WORD(0x24aa));
    }
}

/* 17f0:0022. Allocate the pointer's pictures at campaign launch: the saved background (width + 31 rounded down
   to 32, height + 15 rounded down to 16; planes first allowed in video memory when ds:2544 is set), the strip
   (8 images of the width plus 64, one more plane word) and the mask (one plane); a refusal shows the message
   at 2546, 255e or 257c and leaves the game. The mouse flag (24b4) is the driver's answer unless `no_mouse`;
   the pointer is built from `cursor`, placed at the mouse position (or the origin), the hide depth set to 1
   and the pointer shown (17f0:0486). Returns the mouse flag. */
uint16_t w1_initialize_campaign_pointer(uint16_t cursor, uint16_t no_mouse, uint8_t *state)
{
    if (WORD(0x2544) != 0) {
        W1C_CALL(w1c_allow_video_memory_g13)(W1C_ADDR(0x24b6, 0x1bb0));
    }
    if (W1C_CALL(w1c_allocate_planar_picture_g2)(PICTURE(0x24b6), (uint16_t)((WORD(0x24d4) + 0x1fu) & 0xffe0u),
                                                 (uint16_t)((WORD(0x24d6) + 0xfu) & 0xfff0u)) == 0) {
        W1C_CALL(w1c_fatal_error_g2)(W1C_ADDR(0x2546, 0x1c40));
    }
    if (WORD(0x2544) != 0) {
        W1C_CALL(w1c_allow_video_memory_g13)(W1C_ADDR(0x24d8, 0x1bd2));
    }
    if (W1C_CALL(w1c_allocate_planar_picture_g2)(PICTURE(0x24d8), (uint16_t)(WORD(0x24d4) * 8u + 0x40u),
                                                 WORD(0x24d6)) == 0) {
        W1C_CALL(w1c_fatal_error_g2)(W1C_ADDR(0x255e, 0x1c58));
    }
    if (W1C_CALL(w1c_allocate_planar_picture_with_plane_count_g2)(PICTURE(0x2514),
                                                                  (uint16_t)(WORD(0x24d4) * 8u + 0x40u),
                                                                  WORD(0x24d6), 1) == 0) {
        W1C_CALL(w1c_fatal_error_g2)(W1C_ADDR(0x257c, 0x1c76));
    }
    if (no_mouse == 0) {
        PUT(0x24b4, (uint16_t)(W1C_CALL(w1c_mouse_reset_g13)() != 0));
    } else {
        PUT(0x24b4, 0);
    }
    W1C_CALL(w1c_build_shifted_board_cursor_g3)(cursor);
    if (WORD(0x24b4) == 0) {
        PUT(0x24aa, 0);
        PUT(0x24a8, 0);
    } else {
        W1C_CALL(w1c_read_pointer_xy_g13)(W1C_ADDR(0x24a8, 0x1ba2), W1C_ADDR(0x24aa, 0x1ba4));
    }
    PUT(0x24b0, 1);
    W1C_CALL(w1c_restore_pointer_g2)();
    return WORD(0x24b4);
}
