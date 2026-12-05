#include <stdint.h>

#include "block_hooks.h"

/* 36f1:0c66. Copies a width x height rectangle between two pictures one pixel at a time through the active pixel
   read callback (near pointer at DGROUP b7e0h) and write callback (cc84h), both run as the original; a source
   pixel of colour 0 leaves the destination pixel alone. Pictures are the callbacks' selector words. The row and
   column counters are 16-bit and count down to zero; coordinates wrap at 16 bits. */
W1C_CALLEE_HOOK(int16_t, w1c_pixel_read_g3, (uint16_t picture, int16_t x, int16_t y))
W1C_CALLEE_HOOK(void, w1c_pixel_write_g3, (uint16_t picture, int16_t x, int16_t y, int16_t colour))

void w1_copy_nonzero_picture_pixels(uint16_t source, int16_t source_x, int16_t source_y, uint16_t width,
                                    uint16_t height, uint16_t destination, int16_t destination_x,
                                    int16_t destination_y)
{
    while (height != 0) {
        int16_t read_x = source_x;
        int16_t write_x = destination_x;
        uint16_t columns = width;

        while (columns != 0) {
            int16_t colour = W1C_CALL(w1c_pixel_read_g3)(source, read_x, source_y);

            if (colour != 0) {
                W1C_CALL(w1c_pixel_write_g3)(destination, write_x, destination_y, colour);
            }
            write_x = (int16_t)(write_x + 1);
            read_x = (int16_t)(read_x + 1);
            --columns;
        }
        source_y = (int16_t)(source_y + 1);
        destination_y = (int16_t)(destination_y + 1);
        --height;
    }
}
