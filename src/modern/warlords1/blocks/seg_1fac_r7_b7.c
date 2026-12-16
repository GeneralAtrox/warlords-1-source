#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_io.h"
#include "block_words.h"
#include "hooks_group2.h"
#include "hooks_r5g1.h"
#include "hooks_r6_g2.h"
#include "hooks_r7_g7.h"

/* Sound effect samples (segment 1fac), round 7. */

/* 1fac:0282. Open the sample file named at the DGROUP address `name` (mode string at ds:3bd2), read its size and store
   the length into `length`: the size's low word, or FFFEh when the high word is positive or the low word is FFFFh
   (a size under 64K but FFFFh also gives FFFEh); allocate (length / 16 + 1) paragraphs, copy the file's bytes
   there each plus one (through the run-time's getc: the stream's count word, pointer word, else _filbuf) and close
   the stream. Returns the buffer's segment (the far pointer's offset is 0); 0 when the file does not open, the
   status fails (the system error for ds:3bd5 is reported) or the allocation fails (the fatal message at ds:3be1 is
   printed and the stream stays open). `stream` is the block from ds:8ca6, the run-time's stream table. */
uint16_t w1_read_effect_sample_file(uint16_t name, uint8_t *length)
{
    uint16_t stream = W1C_CALL(w1c_fopen_word_g7)(name, W1C_ADDR(0x3bd2u, 0x31e4u));
    uint8_t status[30];
    uint16_t segment;
    uint16_t offset = 0;
    uint16_t remaining;
    uint8_t *file;

    if (stream == 0) {
        return 0;
    }
    file = (uint8_t *)w1_near_pointer(stream);
    memset(status, 0, sizeof status);
    if (W1C_CALL(w1c_fstat_g7)((int16_t)(int8_t)file[7], status) != 0) {
        W1C_CALL(w1c_report_error_g7)(0x3bd5u);
        return 0;
    }
    {
        const uint16_t low = w1b_word(status, 0, 14);
        const int16_t high = (int16_t)w1b_word(status, 0, 16);

        w1b_put(length, 0, 0, (high < 0 || (high < 1 && low != 0xffffu)) ? low : 0xfffeu);
    }
    segment = W1C_CALL(w1c_allocate_paragraphs_g7)((uint16_t)((w1b_word(length, 0, 0) >> 4) + 1u));
    if (segment == 0) {
        W1C_CALL(w1c_fatal_error_g2)(W1C_ADDR(0x3be1u, 0x31f3u));
        return 0;
    }
    for (remaining = w1b_word(length, 0, 0); remaining != 0; --remaining) {
        int16_t count;
        uint8_t byte;

        file = (uint8_t *)w1_near_pointer(stream);
        count = (int16_t)(w1b_word(file, 0, 2) - 1u);
        w1b_put(file, 0, 2, (uint16_t)count);
        if (count < 0) {
            byte = (uint8_t)W1C_CALL(w1c_filbuf_g7)(stream);
        } else {
            const uint16_t pointer = w1b_word(file, 0, 0);

            w1b_put(file, 0, 0, (uint16_t)(pointer + 1u));
            byte = *(const uint8_t *)w1_near_pointer(pointer);
        }
        *(uint8_t *)w1_dos_pointer(segment, offset) = (uint8_t)(byte + 1u);
        offset = (uint16_t)(offset + 1u);
    }
    (void)W1C_CALL(w1c_fclose_g1)(stream);
    return segment;
}

/* 1fac:00f8. With sound enabled (word at ds:208c): load the effect's sample when its far pointer (record words at
   ds:3ba4 and 3ba6, 10 bytes per effect from ds:3ba0) is null; when there is one, install the effect timer handler,
   program the divisor 48h, call the player the driver table at ds:3b94 holds for the record's driver word (ds:3ba2;
   two entries of offset and segment are modelled) with the sample's offset, segment and length word (ds:3ba8), then
   set divisor 0 and restore the handler. The sample is released unless the retain word (ds:246e) is set and the
   effect is 0. `records` is the block from ds:3ba0. */
void w1_play_sampled_effect(int16_t effect, const uint8_t *enabled, const uint8_t *retain, const uint8_t *records)
{
    const uint16_t record = (uint16_t)((uint16_t)effect * 10u);
    const uint16_t offset_at = (uint16_t)(0x3ba4u + record);

    if (w1b_word(enabled, 0, 0) == 0) {
        return;
    }
    if (w1b_word(records, 0x3ba0u, offset_at) == 0 && w1b_word(records, 0x3ba0u, (uint16_t)(offset_at + 2u)) == 0) {
        W1C_CALL(w1c_cache_effect_sample_g7)(effect);
    }
    if (w1b_word(records, 0x3ba0u, offset_at) != 0 || w1b_word(records, 0x3ba0u, (uint16_t)(offset_at + 2u)) != 0) {
        const uint16_t sample_offset = w1b_word(records, 0x3ba0u, offset_at);
        const uint16_t sample_segment = w1b_word(records, 0x3ba0u, (uint16_t)(offset_at + 2u));
        const uint16_t length = w1b_word(records, 0x3ba0u, (uint16_t)(offset_at + 4u));

        W1C_CALL(w1c_install_effect_timer_g7)();
        (void)W1C_CALL(w1c_set_effect_divisor_g7)(0x48);
        if (w1b_word(records, 0x3ba0u, (uint16_t)(record + 0x3ba2u)) == 1u) {
            W1C_CALL(w1c_effect_player1_g7)(sample_offset, sample_segment, length);
        } else {
            W1C_CALL(w1c_effect_player0_g7)(sample_offset, sample_segment, length);
        }
        (void)W1C_CALL(w1c_set_effect_divisor_g7)(0);
        W1C_CALL(w1c_restore_effect_timer_g7)();
    }
    if (w1b_word(retain, 0, 0) == 0 || effect != 0) {
        W1C_CALL(w1c_release_effect_sample_g7)(effect);
    }
}
