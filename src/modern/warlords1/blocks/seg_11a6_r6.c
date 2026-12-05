#include <stdint.h>

#include "block_words.h"
#include "hooks_r5g1.h"
#include "hooks_r6g1.h"

/* 11a6:0032. Release the planes of the two retail pictures the start-up flagged as loaded: the picture at
   ds:04ec when the word at ds:02ea is 1, then the one at ds:04b0 when the word at ds:02e8 is 1 (3845:094e).
   `flags` is the DGROUP block from ds:02e8 (words 02e8 and 02ea). */
void w1_release_flagged_picture_planes(const uint8_t *flags, uint8_t *picture_04b0, uint8_t *picture_04ec)
{
    if (w1b_word(flags, 0x02e8u, 0x02eau) == 1) {
        W1C_CALL(w1c_release_picture_planes_g1)(picture_04ec);
    }
    if (w1b_word(flags, 0x02e8u, 0x02e8u) == 1) {
        W1C_CALL(w1c_release_picture_planes_g1)(picture_04b0);
    }
}

/* 11a6:0452. Release the planes of the two combat pictures at ds:03c0 and ds:03de (3845:094e, original), ask for
   the resource disk number 2 (1000:059c, original), and report success. */
uint16_t w1_release_retail_combat_pictures(uint8_t *picture_03c0, uint8_t *picture_03de)
{
    W1C_CALL(w1c_release_picture_planes_g1)(picture_03c0);
    W1C_CALL(w1c_release_picture_planes_g1)(picture_03de);
    W1C_CALL(w1c_wait_for_resource_disk_g1)(2);
    return 1;
}

void w1_allow_picture_video_memory(uint8_t *picture, const uint8_t *video_enabled);

/* 11a6:077c. Make a second copy of a planar picture: the destination is allowed video memory (3845:09f2) and
   allocated at the source's width (+4) and height (+6) (3845:029e, original); on success the whole source is
   copied over it through the blit pointer at ds:a6b0 and the answer is 1; when the allocation fails message
   0774h is printed (39e5:09fa, original) and the answer is 0. `source` and `destination` are the pictures at the two addresses, `video` the word at ds:8712. */
uint16_t w1_duplicate_planar_picture(uint16_t source_address, uint16_t destination_address, const uint8_t *source,
                                     uint8_t *destination, const uint8_t *video)
{
    uint16_t width = (uint16_t)(source[4] | ((uint16_t)source[5] << 8));
    uint16_t height = (uint16_t)(source[6] | ((uint16_t)source[7] << 8));

    w1_allow_picture_video_memory(destination, video);
    if (W1C_CALL(w1c_allocate_planar_picture_g1)(destination, (int16_t)width, height) != 0) {
        W1C_CALL(w1c_pin_blit8_g1)(source_address, 0, 0, (int16_t)width, (int16_t)height, destination_address, 0, 0);
        return 1;
    }
    W1C_CALL(w1c_print_error_g1)(0x774);
    return 0;
}
