#include "sampled_sound.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { HEADER_BYTES = 44, PERIOD_COUNTS = 72 };

static const char *const file_names[W1_SOUND_COUNT] = {
    "WAR.SJH", "DRUMROLL.SJH", "DRAMATIC.SJH", "HORN.SJH", "RING.SJH"
};

/* 16,572 Hz interrupts; the horn holds each sample for three of them. */
static unsigned sample_rate(W1Sound sound)
{
    return sound == W1_SOUND_HORN ? 5524u : 8286u;
}

static void put_u32(uint8_t *out, uint32_t value)
{
    for (int i = 0; i < 4; ++i) out[i] = (uint8_t)(value >> (8 * i));
}

static void put_u16(uint8_t *out, unsigned value)
{
    out[0] = (uint8_t)value;
    out[1] = (uint8_t)(value >> 8);
}

static void write_header(uint8_t *wave, uint32_t samples, unsigned rate)
{
    memcpy(wave, "RIFF", 4);
    put_u32(wave + 4, 36 + samples);
    memcpy(wave + 8, "WAVEfmt ", 8);
    put_u32(wave + 16, 16);
    put_u16(wave + 20, 1);   /* PCM */
    put_u16(wave + 22, 1);   /* mono */
    put_u32(wave + 24, rate);
    put_u32(wave + 28, rate);
    put_u16(wave + 32, 1);
    put_u16(wave + 34, 8);
    memcpy(wave + 36, "data", 4);
    put_u32(wave + 40, samples);
}

size_t w1_render_sound_wave(const char *folder, W1Sound sound, uint8_t **wave)
{
    char path[600];
    FILE *file;
    long length;
    *wave = NULL;
    if (sound >= W1_SOUND_COUNT ||
        snprintf(path, sizeof path, "%s/%s", folder, file_names[sound]) >= (int)sizeof path)
        return 0;
    file = fopen(path, "rb");
    if (!file) return 0;
    if (fseek(file, 0L, SEEK_END) || (length = ftell(file)) <= 0 || length > 0x100000L ||
        fseek(file, 0L, SEEK_SET)) {
        fclose(file);
        return 0;
    }
    uint8_t *out = malloc(HEADER_BYTES + (size_t)length);
    if (!out) {
        fclose(file);
        return 0;
    }
    uint8_t *samples = out + HEADER_BYTES;
    size_t count = fread(samples, 1, (size_t)length, file);
    fclose(file);
    /* The speaker is on for 72 - N counts of each period: the louder the
     * sample, the shorter the low time. Centre the duty cycle on 128. */
    uint32_t sum = 0;
    for (size_t i = 0; i < count; ++i) {
        unsigned low = samples[i] + 1u;
        samples[i] = (uint8_t)(low > PERIOD_COUNTS ? 0 : PERIOD_COUNTS - low);
        sum += samples[i];
    }
    long mean = count ? (long)(sum / count) : 0;
    for (size_t i = 0; i < count; ++i) {
        long level = 128 + ((long)samples[i] - mean) * 127 / 36;
        samples[i] = (uint8_t)(level < 0 ? 0 : level > 255 ? 255 : level);
    }
    write_header(out, (uint32_t)count, sample_rate(sound));
    *wave = out;
    return HEADER_BYTES + count;
}

unsigned w1_sound_ticks(size_t wave_bytes, W1Sound sound)
{
    if (wave_bytes <= HEADER_BYTES) return 0;
    return (unsigned)((uint32_t)(wave_bytes - HEADER_BYTES) * 182UL /
                      ((uint32_t)sample_rate(sound) * 10UL)) + 1;
}
