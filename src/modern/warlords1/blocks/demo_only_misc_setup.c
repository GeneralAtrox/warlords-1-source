#include <stdint.h>

#include "block_hooks.h"
#include "block_io.h"
#include "block_words.h"

/* Demo 1.02 setup-screen helpers with no Retail C: the delay-loop calibration of the speaker sweeps and the
   picture recolouring preview. */

/* Retail 36b9:001f (blocks/seg_36e6_r5.c): INT 1Ah AH=0, CX:DX, optionally stored low word first. */
uint32_t w1_read_bios_tick_count(uint16_t *destination);

/* Demo 1000:201e (168 bytes). The loop count the speaker sweeps 1000:1faa and 1000:1fe2 scale their tone
   periods by. A cached word at DGROUP 06ach other than -1 is returned as it is. Otherwise it waits for the BIOS
   tick count to pass the one it read first, then counts reads until the count passes that first value plus one
   (32-bit signed comparisons, a 16-bit counter); the count divided by 256, at least 1, is cached and returned. */
uint16_t w1_demo_calibrate_delay_loop(uint8_t *cached)
{
    uint16_t first[2];
    uint16_t count = 0;

    if (w1b_word(cached, 0, 0) != 0xffffu)
        return w1b_word(cached, 0, 0);
    (void)w1_read_bios_tick_count(first);
    {
        int32_t start = (int32_t)(((uint32_t)first[1] << 16) | first[0]);

        while (!((int32_t)w1_read_bios_tick_count(0) > start)) {
        }
        start = (int32_t)((uint32_t)start + 1u);
        while (!((int32_t)w1_read_bios_tick_count(0) > start))
            count = (uint16_t)(count + 1u);
    }
    count = (uint16_t)(count >> 8);
    if (count == 0)
        count = 1;
    w1b_put(cached, 0, 0, count);
    return count;
}

W1C_CALLEE_HOOK(void, w1c_demo_feedback_tone, (void))
W1C_CALLEE_HOOK(void, w1c_demo_text_at_cell, (int16_t column, uint16_t row, uint16_t text, uint16_t ink,
                                              uint16_t paper))
W1C_CALLEE_HOOK(void, w1c_demo_wait_setup_key, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_demo_select_write_plane_rc, (uint16_t plane))
W1C_CALLEE_HOOK(void, w1c_demo_copy_to_scanlines, (uint16_t source_segment, uint16_t source_offset,
                                                   uint16_t source_words, uint16_t destination_words,
                                                   uint16_t destination_x, uint16_t first_row, uint16_t width,
                                                   uint16_t height))

/* Demo 1000:1b46 (660 bytes). `color` (its low byte) replaces the colour in the byte at DGROUP 06a6h: when they
   differ, every pixel of that colour in rows [06a8h], up to [06aah], of the four-plane picture at DGROUP 02cch
   (+8 words a row, +0ah plane segments, +18h plane count) takes the new colour. It then sounds the feedback tone,
   shows "ready to display" on text row 21 until a key, copies each plane (last first) to the display rows at
   the width of the picture at [7ddch], shows "hit key to continue" until a key and records the new colour. */
void w1_demo_recolor_picture_rows_and_display(uint16_t color, uint8_t *current, const uint8_t *rows,
                                              const uint8_t *picture, const uint8_t *screen)
{
    uint8_t old = current[0];
    uint16_t words = w1b_word(picture, 0, 8);
    uint16_t offset = (uint16_t)((uint16_t)(words * w1b_word(rows, 0, 0)) << 1);
    uint16_t count = (uint16_t)((uint16_t)(w1b_word(rows, 0, 2) - w1b_word(rows, 0, 0)) * words);
    uint16_t fill[4], segment[4];
    uint16_t plane, i;

    if ((uint8_t)color == old)
        return;
    for (plane = 0; plane < 4; ++plane) {
        fill[plane] = (color & (1u << plane)) ? 0xffffu : 0;
        segment[plane] = w1b_word(picture, 0, (uint16_t)(0x0a + 2u * plane));
    }
    for (i = 0; i < count; ++i) {
        uint16_t value[4], unlike = 0, match;

        for (plane = 0; plane < 4; ++plane) {
            value[plane] = w1b_word((const uint8_t *)w1_dos_pointer(segment[plane], offset), 0, 0);
            if (!(old & (1u << plane)))
                unlike = (uint16_t)(unlike | value[plane]);
        }
        match = (uint16_t)~unlike;
        for (plane = 0; plane < 4; ++plane)
            match = (uint16_t)(match & ((old & (1u << plane)) ? value[plane] : 0xffffu));
        for (plane = 0; plane < 4; ++plane) {
            uint8_t *word = (uint8_t *)w1_dos_pointer(segment[plane], offset);

            w1b_put(word, 0, 0, (uint16_t)((w1b_word(word, 0, 0) & (uint16_t)~match) | (fill[plane] & match)));
        }
        offset = (uint16_t)(offset + 2u);
    }
    W1C_CALL(w1c_demo_feedback_tone)();
    W1C_CALL(w1c_demo_text_at_cell)(0, 0x15, 0x656, 0x0f, 0);
    W1C_CALL(w1c_demo_wait_setup_key)();
    W1C_CALL(w1c_demo_text_at_cell)(0, 0x15, 0x66a, 3, 0);
    for (plane = picture[0x18]; plane-- != 0;) {
        (void)W1C_CALL(w1c_demo_select_write_plane_rc)(plane);
        W1C_CALL(w1c_demo_copy_to_scanlines)(w1b_word(picture, 0, (uint16_t)(0x0a + 2u * plane)), 0, words,
                                             w1b_word(screen, 0, 0), 0, 0, words, 0xb4);
    }
    W1C_CALL(w1c_demo_text_at_cell)(0, 0x15, 0x67e, 0x0f, 0);
    W1C_CALL(w1c_demo_wait_setup_key)();
    W1C_CALL(w1c_demo_text_at_cell)(0, 0x15, 0x692, 3, 0);
    current[0] = (uint8_t)color;
}
