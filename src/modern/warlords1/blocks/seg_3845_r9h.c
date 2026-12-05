#include <stdint.h>

#include "block_io.h"
#include "hooks_group2.h"
#include "hooks_r9h.h"

/* Display driver set-up (segment 3845), round 9 batch h. */

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

static void put_word(uint8_t *at, uint16_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
}

static void put_far(uint8_t *at, uint16_t offset, uint16_t segment)
{
    put_word(at, offset);
    put_word(at + 2, segment);
}

/* 3845:0064 initialize_campaign_display. Descriptor `index` (1Ah bytes each at ds:882c; its address to ds:8916):
   row offsets (3845:0008 with words +2, +6, +0Ch, +0Ah), pixel packing (3845:0222, +12h), video mode (3947:0008,
   +14h), the screen picture at ds:880e (rectangle 0, 0, +4, +6; plane segment +2 to 8816h, planes 8824h/8825h 0,
   plane count +0Eh to 8826h with +8 repeated in 8818h.., 8820h 0, row table b392h), then by adapter type (+0) the
   blit, masked blit, pixel and glyph callbacks (a6b0h, b7d8h, cc84h, b7e0h) of segment 37bdh (types 0-2) or 36f1h (stored as the load image's 27bdh and 26f1h)
   (3, 4, 5, 8; 4 and 8 then call 36f1:0006 with 0); types 6, 7 and above 8 set none. `screen` is ds:880e..8827. */
void w1_initialize_campaign_display_r9h(int16_t index, const uint8_t *descriptors, uint8_t *descriptor_ref,
                                        uint8_t *screen, uint8_t *blit, uint8_t *mask_blit, uint8_t *pixel,
                                        uint8_t *glyph)
{
    uint16_t address = (uint16_t)(0x1a * index + 0x882c);
    const uint8_t *d = descriptors + (uint16_t)(address - 0x882c);
    unsigned count;
    unsigned i;

    put_word(descriptor_ref, address);
    W1C_CALL(w1c_build_display_row_offsets_r9h)((int16_t)word_at(d + 2), (int16_t)word_at(d + 6),
                                                (int16_t)word_at(d + 0xc), (int16_t)word_at(d + 0xa));
    W1C_CALL(w1c_initialize_pixel_packing_r9h)(word_at(d + 0x12));
    W1C_CALL(w1c_set_video_mode_r9h)(word_at(d + 0x14));
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)((uint64_t *)screen, 0, 0, word_at(d + 4), word_at(d + 6));
    put_word(screen + 8, word_at(d + 2));
    screen[0x16] = 0;
    screen[0x17] = 0;
    count = d[0xe];
    screen[0x18] = (uint8_t)count;
    for (i = 0; i < count; ++i) {
        put_word(screen + 0xa + 2 * i, word_at(d + 8));
    }
    put_word(screen + 0x12, 0);
    put_word(screen + 0x14, 0xb392);
    switch (word_at(d)) {
    case 0:
    case 1:
    case 2:
        put_far(blit, 0x01ba, 0x27bd);
        put_far(mask_blit, 0x0732, 0x27bd);
        put_far(pixel, 0x000a, 0x27bd);
        put_far(glyph, 0x00e4, 0x27bd);
        break;
    case 4:
    case 8:
        put_far(blit, 0x02d8, 0x26f1);
        put_far(mask_blit, 0x0c66, 0x26f1);
        put_far(pixel, word_at(d) == 4 ? 0x0064 : 0x019e, 0x26f1);
        put_far(glyph, word_at(d) == 4 ? 0x010c : 0x0246, 0x26f1);
        W1C_CALL(w1c_update_mismatch_mask_r9h)(0);
        break;
    case 3:
    case 5:
        put_far(blit, 0x02d8, 0x26f1);
        put_far(mask_blit, 0x0c66, 0x26f1);
        put_far(pixel, 0x0064, 0x26f1);
        put_far(glyph, 0x010c, 0x26f1);
        break;
    default:
        break;
    }
}
