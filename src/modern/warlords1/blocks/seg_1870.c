#include <stdint.h>
#include "block_edition.h"

#include "hooks_group2.h"

/* 1870:00f6. The eight 24-byte campaign bitmap font descriptors from DGROUP b718h, each handed to
   3587:03c4 (which frees the descriptor when bit 0 of its byte at +14h is set). */
void w1_process_campaign_bitmap_font_descriptors(void)
{
    uint16_t descriptor = W1C_ADDR(0xb718u, 0xa946u);

    for (uint16_t count = 8; count != 0; --count) {
        W1C_CALL(w1c_release_font_descriptor_g2)(descriptor);
        descriptor = (uint16_t)(descriptor + 0x18u);
    }
}
