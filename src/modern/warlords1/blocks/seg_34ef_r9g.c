#include <stdint.h>
#include "block_edition.h"
#include "block_hooks.h"
#include "block_io.h"
#include "hooks_r5_g2.h"
#include "hooks_r5g1.h"
#include "hooks_r6_g2.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g8.h"

/* Round 9 g: the masked sprite draw (34ef:00ac). */

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

/* 34ef:00ac (destination picture, source rectangle {x, y, width, height}, x, y, mask picture, mask x, mask y):
   x and y move by the drawing context (word DS:AE2Eh: +2, +4). The sprite is copied into the scratch picture at
   DS:862Eh (width + 1Eh, 16-pixel aligned at x & 0Fh) through the blit at DS:A6B0h; with the graphics flag
   (DS:8712h) the mask picture's area goes the same way into a second scratch picture at DS:864Ch (the mask's
   plane count, byte +18h, filled with ink 0Fh first). The masked blit at DS:B7D8h then draws the scratch onto the
   context's picture at (x & ~0Fh, y), the pointer hidden meanwhile. */
void w1_draw_masked_sprite_r9g(uint16_t destination, const uint8_t *rect, int16_t x, int16_t y,
                               uint16_t mask, int16_t mask_x, int16_t mask_y, const uint8_t *context,
                               const uint8_t *graphics)
{
    uint8_t *sprite = (uint8_t *)w1_near_pointer(W1C_ADDR(0x862e, 0x7afc));
    uint8_t *shade = (uint8_t *)w1_near_pointer(W1C_ADDR(0x864c, 0x7b1a));
    const uint8_t *ctx;
    int16_t width, height, left;
    uint16_t mask_picture = 0;

    W1C_CALL(w1c_hide_pointer_g2)();
    ctx = w1_near_pointer(word_at(context));
    x = (int16_t)(x + word_at(ctx + 2));
    y = (int16_t)(y + word_at(ctx + 4));
    width = (int16_t)(word_at(rect + 4) + 0x1e);
    height = (int16_t)word_at(rect + 6);
    left = (int16_t)(x & 0xf);
    (void)W1C_CALL(w1c_allocate_planar_picture_g1)(sprite, width, (uint16_t)height);
    W1C_CALL(w1c_prepare_picture_g8)(W1C_ADDR(0x862e, 0x7afc), 0);
    W1C_CALL(w1c_pin_blit8_g1)(destination, (int16_t)word_at(rect), (int16_t)word_at(rect + 2),
                               (int16_t)word_at(rect + 4), height, W1C_ADDR(0x862e, 0x7afc), left, 0);
    if (word_at(graphics) != 0) {
        (void)W1C_CALL(w1c_allocate_planar_picture_with_plane_count_g2)(shade, (uint16_t)width, (uint16_t)height,
                                                                         ((const uint8_t *)w1_near_pointer(mask))[0x18]);
        W1C_CALL(w1c_prepare_picture_g8)(W1C_ADDR(0x864c, 0x7b1a), 0xf);
        W1C_CALL(w1c_pin_blit8_g1)(mask, mask_x, mask_y,
                                   (int16_t)word_at(rect + 4), height, W1C_ADDR(0x864c, 0x7b1a), left, 0);
        mask_picture = W1C_ADDR(0x864c, 0x7b1a);
    }
    W1C_CALL(w1c_pin_blit11_g1)(W1C_ADDR(0x862e, 0x7afc), 0, 0, width, height, word_at(ctx), (int16_t)(x & 0xfff0), y,
                                mask_picture, 0, 0);
    (void)W1C_CALL(w1c_release_picture_planes_g1)(sprite);
    if (mask_picture != 0)
        (void)W1C_CALL(w1c_release_picture_planes_g1)(shade);
    W1C_CALL(w1c_restore_pointer_g2)();
}
