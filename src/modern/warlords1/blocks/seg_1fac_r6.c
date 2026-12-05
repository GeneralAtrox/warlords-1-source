#include <stdint.h>


int16_t w1_dos_free_memory_segment(uint16_t segment);

/* Cached sound-effect samples (segment 1fac). Each effect has a 10-byte record from ds:3ba0; the far pointer
   to its sample (offset, segment) is at +4 and +6. */

static void release_sample(uint8_t *record)
{
    if ((record[0] | record[1] | record[2] | record[3]) != 0) {
        (void)w1_dos_free_memory_segment((uint16_t)(record[2] | ((uint16_t)record[3] << 8)));
        record[0] = record[1] = record[2] = record[3] = 0;
    }
}

/* 1fac:01fe. Free the effect's cached sample by its segment when either word of its far pointer is nonzero,
   then clear both words. The record address is 3ba4h + effect * 10 in 16-bit arithmetic; `samples` is the
   block from ds:3ba4 (five records), and the effect selects one of them (an effect and effect - 32768 share). */
void w1_release_effect_sample(int16_t effect, uint8_t *samples)
{
    uint16_t address = (uint16_t)(0x3ba4u + (uint16_t)((uint16_t)effect * 10u));

    release_sample(samples + ((int32_t)address - 0x3ba4));
}

/* 1fac:023c. Release the cached sample of each of the five effects, in order. */
void w1_release_all_effect_samples(uint8_t *samples)
{
    for (uint16_t index = 0; index < 5u; ++index) {
        release_sample(samples + index * 10u);
    }
}
