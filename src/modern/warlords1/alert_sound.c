#include "alert_sound.h"
#include <stdint.h>
#include <string.h>

const char *w1_toggle_sound(int16_t *enabled)
{
    *enabled = !*enabled;
    return *enabled ? " Sound Off" : " Sound On ";
}

static void write_le32(unsigned char *out, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) out[i] = (unsigned char)(value >> (8 * i));
}

void w1_render_alert_wave(unsigned char *wave)
{
    /* Mono unsigned 8-bit PCM. Use a phase accumulator to preserve the
     * original PIT frequency even when a period spans a fraction of a sample. */
    const uint32_t period = (uint32_t)W1_ALERT_SAMPLE_RATE * W1_ALERT_DIVISOR;
    uint32_t phase = 0;
    memset(wave, 0, W1_ALERT_WAVE_BYTES);
    memcpy(wave, "RIFF", 4);
    write_le32(wave + 4, W1_ALERT_WAVE_BYTES - 8);
    memcpy(wave + 8, "WAVEfmt ", 8);
    write_le32(wave + 16, 16);
    wave[20] = wave[22] = wave[32] = 1;
    wave[34] = 8;
    write_le32(wave + 24, W1_ALERT_SAMPLE_RATE);
    write_le32(wave + 28, W1_ALERT_SAMPLE_RATE);
    memcpy(wave + 36, "data", 4);
    write_le32(wave + 40, W1_ALERT_SAMPLES);
    for (unsigned i = 0; i < W1_ALERT_SAMPLES; ++i) {
        wave[44 + i] = phase < (uint32_t)W1_ALERT_SAMPLE_RATE * ((W1_ALERT_DIVISOR + 1) / 2) ? 160 : 96;
        phase += 1193182;
        if (phase >= period) phase -= period;
    }
}
