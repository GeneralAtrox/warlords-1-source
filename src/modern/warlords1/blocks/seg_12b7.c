#include <stdint.h>

#include "block_words.h"

/* 12b7:0002. After the sound driver is loaded: DGROUP b70e/b710 is the driver's far address (offset, segment)
   and `entries` the 11 offsets of its entry table, read through that far pointer. Each becomes offset + the
   driver's offset with the carry added to the segment as 0x1000 (a 16-bit segment step of 64 KB). Entry 2 keeps
   only its offset word; the others store offset and segment words at their DGROUP slots. */
void w1_relocate_sound_driver_entry_table(const uint8_t *driver, const uint8_t *entries, uint8_t *entry0,
                                          uint8_t *entry1, uint8_t *entry2, uint8_t *entry3, uint8_t *entry4,
                                          uint8_t *entry5, uint8_t *entry6, uint8_t *entry7, uint8_t *entry8,
                                          uint8_t *entry9, uint8_t *entry10)
{
    uint8_t *const slots[11] = {entry0, entry1, entry2, entry3, entry4, entry5,
                                entry6, entry7, entry8, entry9, entry10};
    for (uint16_t index = 0; index < 11; ++index) {
        uint32_t sum = (uint32_t)w1b_word(entries, 0, (uint16_t)(2u * index)) + w1b_word(driver, 0, 0);
        w1b_put(slots[index], 0, 0, (uint16_t)sum);
        if (index != 2) {
            w1b_put(slots[index], 0, 2, (uint16_t)(w1b_word(driver, 0, 2) + (sum >> 16) * 0x1000u));
        }
    }
}
