#ifndef WARLORDS1_ALERT_SOUND_H
#define WARLORDS1_ALERT_SOUND_H
#include <stdint.h>

/* Returns the next available sound menu action. */
const char *w1_toggle_sound(int16_t *enabled);

/* The original timer interrupt stops this speaker note on its second tick. */
enum {
    W1_ALERT_DIVISOR = 0x1521,
    W1_ALERT_TICKS = 2,
    W1_ALERT_SAMPLE_RATE = 22050,
    W1_ALERT_SAMPLES = (W1_ALERT_SAMPLE_RATE * 65536ULL * W1_ALERT_TICKS + 596591) / 1193182,
    W1_ALERT_WAVE_BYTES = 44 + W1_ALERT_SAMPLES + (W1_ALERT_SAMPLES & 1)
};

void w1_render_alert_wave(unsigned char *wave);
#endif
