#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include "alert_sound.h"
#include "game_board.h"
#include "sampled_sound.h"
#include "sound_win32.h"

void w1_play_board_sounds(void)
{
    if (w1_take_board_alert()) {
        static unsigned char wave[W1_ALERT_WAVE_BYTES];
        if (!wave[0]) w1_render_alert_wave(wave);
        PlaySoundA((const char *)wave, NULL, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
    }
    int sound = w1_take_board_sound();
    if (sound >= 0 && sound < W1_SOUND_COUNT) {
        static uint8_t *samples[W1_SOUND_COUNT];
        if (!samples[sound]) w1_render_sound_wave(w1_board_sound_folder(), (W1Sound)sound, &samples[sound]);
        if (samples[sound])
            PlaySoundA((const char *)samples[sound], NULL, SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
    }
}
