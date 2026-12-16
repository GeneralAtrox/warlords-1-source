#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "hooks_r10c.h"

/* Saved-game slot scan (segment 1000), round 10 batch c. Block form from the disassembly. */

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

static void set_word(uint8_t *at, uint16_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
}

/* 1000:008e scan_saved_game_slots. The selected slot ds:a6b8 = -1 and "any saved" ds:b28c = 0. For slots 7
   down to 0: the path ds:9596 = save folder ds:b2e8 + the slot's name (table ds:ba), opened "rb" with the
   run-time fopen. Open: present flag ds:a6ba[slot] = 1, 16 name bytes read to ds:95e6, then a version word
   to a local; version 2000 sets ds:b28c and the readable flag ds:a6ca[slot]; the name is copied to the slot's
   16 bytes at ds:a6da and the file closed. Missing: both flags 0 and "not used" (ds:cd) copied. `slots`
   starts at ds:a6b8, `strings` at ds:42 (names, the table at bah, "rb" at cah and "not used" at cdh). */
void w1_scan_saved_game_slots_r10c(uint8_t *slots, uint8_t *any, uint8_t *path, uint8_t *name,
                                   const uint8_t *folder, const uint8_t *strings)
{
    int16_t slot;

    set_word(slots, 0xffff);
#ifdef W1C_DEMO_102
    (void)any; /* 1000:008e has no compatibility aggregate or version array. */
#else
    set_word(any, 0);
#endif
    for (slot = 7; slot >= 0; --slot) {
        uint16_t file_name = word_at(strings + 0x78 + slot * 2);
        uint16_t stream;
        size_t length = strlen((const char *)folder);

        memcpy(path, folder, length + 1);
        strcpy((char *)path + length, (const char *)strings + (uint16_t)(file_name - 0x42));
        stream = W1C_CALL(w1c_fopen_r10c)(W1C_ADDR(0x9596, 0x8a5c), 0xca);
        if (stream != 0) {

            set_word(slots + 2 + slot * 2, 1);
            W1C_CALL(w1c_fread_r10c)(name, 0x10, 1, stream);
#ifndef W1C_DEMO_102
            uint8_t version[16] = {0};
            W1C_CALL(w1c_fread_r10c)(version, 2, 1, stream);
            if (word_at(version) == 0x7d0) {
                set_word(any, 1);
                set_word(slots + 0x12 + slot * 2, 1);
            }
#endif
            strcpy((char *)slots + W1C_ADDR(0x22, 0x12) + slot * 16, (const char *)name);
            W1C_CALL(w1c_fclose_r10c)(stream);
        } else {
            set_word(slots + 2 + slot * 2, 0);
#ifndef W1C_DEMO_102
            set_word(slots + 0x12 + slot * 2, 0);
#endif
            memcpy(slots + W1C_ADDR(0x22, 0x12) + slot * 16, strings + (0xcd - 0x42), 9);
        }
    }
}
