#ifndef WARLORDS1_SAMPLED_SOUND_H
#define WARLORDS1_SAMPLED_SOUND_H

#include <stddef.h>
#include <stdint.h>

/* The retail sampled effects, played by 1fac:00F8 through the PC speaker.
 * Each .SJH byte plus one is the low time of a pulse in a 72-count PIT
 * period (16,572 Hz). Each sample lasts two periods, three for the horn. */
typedef enum {
    W1_SOUND_WAR,      /* battles and razing, 1a12:0C4C and 3043:0181 */
    W1_SOUND_DRUMROLL, /* Start on the setup screen, 26d5:02CD */
    W1_SOUND_DRAMATIC, /* a hero enters a ruin, 307e:03D1 */
    W1_SOUND_HORN,     /* the title and the last human's victory, 1260:02CE and 1b90:039C */
    W1_SOUND_RING,     /* effect 4 in the table at DS:3BA0; no code in retail 2.10 plays it */
    W1_SOUND_COUNT
} W1Sound;

/* Convert one effect file to an 8-bit mono RIFF wave in memory, at the
 * original sample rate. Returns the byte count, or 0 if the file is missing. */
size_t w1_render_sound_wave(const char *folder, W1Sound sound, uint8_t **wave);
/* Play length in BIOS ticks (18.2 per second), for the original's wait. */
unsigned w1_sound_ticks(size_t wave_bytes, W1Sound sound);

#endif
