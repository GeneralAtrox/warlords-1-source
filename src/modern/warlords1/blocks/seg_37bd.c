#include <stdint.h>
#include "block_edition.h"

#include "block_hooks.h"

/* 37bd:0732. Draws a rectangle of a source picture to a destination picture (or the EGA screen, descriptor
   0x880e) through a mask picture, one bit plane at a time. A picture descriptor's words: +8 the row stride in
   words, +0xa up to four plane segments, +0x18 (source only) the plane count. Per plane the original selects it
   on the display (366c:0014) and calls the masked word copy: 366c:0055 into the screen plane (row table at
   DGROUP 0xb392) or 366c:00ea into a picture plane. The mask uses its first plane for every plane drawn.

   A DOS segment is a pointer to offset 0 of its buffer here, and each descriptor field the original reads
   through a DGROUP word is its own pointer: `*_stride` the +8 words, `*_plane0..3` the plane buffers (the
   screen's are the words at 0x8818..), the source and mask descriptors are not passed (only their fields
   are read), `destination` is 0x880e or a picture descriptor, `word_shift` DGROUP 0xa91e (width pixels to words) and `byte_shift`
   0xb8a2 (x pixels to bytes). */
W1C_CALLEE_HOOK(uint16_t, w1c_select_display_plane, (uint16_t plane))

void w1_draw_masked_words_to_screen_plane(const uint8_t *source, uint16_t source_offset, int16_t source_stride,
                                          uint8_t *destination, uint16_t destination_x, int16_t first_row,
                                          int16_t width, int16_t height, const uint8_t *mask,
                                          uint16_t mask_offset, int16_t mask_stride, const uint8_t *rows);
void w1_masked_copy_words_separate_segments(const uint8_t *source, uint16_t source_offset, int16_t source_stride,
                                            uint8_t *destination, uint16_t destination_offset,
                                            int16_t destination_stride, int16_t width, int16_t height,
                                            const uint8_t *mask, uint16_t mask_offset, int16_t mask_stride);

static uint16_t word(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint16_t sar16(uint16_t value, unsigned count)
{
    return (uint16_t)((int32_t)(int16_t)value >> (count & 31u));
}

void w1_draw_masked_picture_planes(int16_t source_x, int16_t source_y, int16_t width, int16_t height,
                                   uint16_t destination, int16_t destination_x, int16_t destination_y,
                                   int16_t mask_x, int16_t mask_y, const uint8_t *source_stride,
                                   const uint8_t *source_plane_count, const uint8_t *source_plane0,
                                   const uint8_t *source_plane1, const uint8_t *source_plane2,
                                   const uint8_t *source_plane3, const uint8_t *destination_stride,
                                   uint8_t *destination_plane0, uint8_t *destination_plane1,
                                   uint8_t *destination_plane2, uint8_t *destination_plane3,
                                   const uint8_t *mask_stride, const uint8_t *mask_plane0, uint8_t *screen_plane0,
                                   uint8_t *screen_plane1, uint8_t *screen_plane2, uint8_t *screen_plane3,
                                   const uint8_t *rows, const uint8_t *word_shift, const uint8_t *byte_shift)
{
    const uint8_t *const source_planes[4] = { source_plane0, source_plane1, source_plane2, source_plane3 };
    uint8_t *const destination_planes[4] = { destination_plane0, destination_plane1, destination_plane2,
                                             destination_plane3 };
    uint8_t *const screen_planes[4] = { screen_plane0, screen_plane1, screen_plane2, screen_plane3 };
    const unsigned shift = byte_shift[0];
    const uint16_t source_offset = (uint16_t)((uint16_t)(word(source_stride) * (uint16_t)source_y) * 2u +
                                              sar16((uint16_t)source_x, shift));
    const uint16_t mask_offset = (uint16_t)((uint16_t)(word(mask_stride) * (uint16_t)mask_y) * 2u +
                                            sar16((uint16_t)mask_x, shift));
    const int16_t words = (int16_t)sar16((uint16_t)width, word_shift[0]);
    const uint8_t planes = source_plane_count[0];

    for (uint16_t plane = 0; plane < planes; ++plane) {
        (void)W1C_CALL(w1c_select_display_plane)(plane);
        if (destination == W1C_SCREEN) {
            w1_draw_masked_words_to_screen_plane(source_planes[plane], source_offset, (int16_t)word(source_stride),
                                                 screen_planes[plane], sar16((uint16_t)destination_x, byte_shift[0]),
                                                 destination_y, words, height, mask_plane0, mask_offset,
                                                 (int16_t)word(mask_stride), rows);
        } else {
            const uint16_t destination_offset = (uint16_t)((uint16_t)(word(destination_stride) *
                                                                     (uint16_t)destination_y) * 2u +
                                                           sar16((uint16_t)destination_x, shift));
            w1_masked_copy_words_separate_segments(source_planes[plane], source_offset, (int16_t)word(source_stride),
                                                   destination_planes[plane], destination_offset,
                                                   (int16_t)word(destination_stride), words, height, mask_plane0,
                                                   mask_offset, (int16_t)word(mask_stride));
        }
    }
}
