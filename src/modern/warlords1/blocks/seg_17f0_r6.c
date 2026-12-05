#include <stdint.h>

#include "block_io.h"
#include "hooks_r6_g2.h"

/* Board pointer and picture helpers (segment 17f0). */

static uint16_t word_of(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

/* 17f0:05fa. Release the picture planes that hold the background saved under the board pointer (the picture
   descriptor at ds:24b6) when the game exits to DOS. */
void w1_release_board_pointer_background(uint8_t *picture)
{
    (void)W1C_CALL(w1c_release_picture_planes_g2)(picture);
}

/* 17f0:0662. When the display guard word (ds:871a) is zero: on first use (the flag word zero) allocate the
   one-plane mask picture from the source's width and height (a failure shows the setup message at ds:25c2,
   waits for a key and leaves the game), then fill the mask: for each source word, a mask word of the bits
   where the four plane words match `key` (plane p set where key bit p is set). The source picture lists its
   four plane segments from +0ah, its words per plane are the words at +6 times +8; the mask's plane segment
   is its word at +0ah. */
void w1_build_planar_picture_mask(uint8_t *initialized, const uint8_t *source, uint8_t *mask, uint16_t key,
                                  const uint8_t *display_guard)
{
    uint16_t segments[4];
    uint16_t offset = 0;
    uint16_t remaining;
    uint16_t plane;

    if (word_of(display_guard) != 0) {
        return;
    }
    if (word_of(initialized) == 0) {
        if (W1C_CALL(w1c_allocate_planar_picture_with_plane_count_g2)(mask, word_of(source + 4),
                                                                     word_of(source + 6), 1) == 0) {
            W1C_CALL(w1c_setup_message_g2)(0, 0, 0x25c2, 0x0f, 0);
            W1C_CALL(w1c_wait_for_setup_key_g2)();
            W1C_CALL(w1c_exit_game_to_dos_g2)();
        }
        initialized[0] = 1;
        initialized[1] = 0;
    }
    for (plane = 0; plane < 4u; ++plane) {
        segments[plane] = word_of(source + 0x0a + 2u * plane);
    }
    remaining = (uint16_t)(word_of(source + 6) * word_of(source + 8));
    while (remaining != 0) {
        uint16_t selected = 0xffffu;
        uint16_t rejected = 0;
        uint8_t *destination;

        for (plane = 0; plane < 4u; ++plane) {
            const uint8_t *word = (const uint8_t *)w1_dos_pointer(segments[plane], offset);
            uint16_t value = word_of(word);

            if ((key >> plane) & 1u) {
                selected &= value;
            } else {
                rejected |= value;
            }
        }
        destination = (uint8_t *)w1_dos_pointer(word_of(mask + 10), offset);
        destination[0] = (uint8_t)(selected & (uint16_t)~rejected);
        destination[1] = (uint8_t)((selected & (uint16_t)~rejected) >> 8);
        offset = (uint16_t)(offset + 2u);
        --remaining;
    }
}
