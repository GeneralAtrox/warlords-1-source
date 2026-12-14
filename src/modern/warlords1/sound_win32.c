/* Windows sound output: a waveOut stream fed by the software mixer on its own thread, so the
 * 3952 speaker sequencer and the sampled effects play together without cutting each other off. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#include "game_board.h"
#include "sampled_sound.h"
#include "sound_mixer.h"
#include "sound_win32.h"

enum { BUFFERS = 4, FRAMES = 735, HEADER_BYTES = 44 }; /* four buffers of a 30th of a second */

static W1Mixer mixer;
static CRITICAL_SECTION lock;
static HWAVEOUT device;
static WAVEHDR headers[BUFFERS];
static int16_t buffers[BUFFERS][FRAMES];
static HANDLE wake, pump;
static volatile LONG running;
static int device_state; /* 0 not opened yet, 1 open, -1 no output device */

static void queue_buffer(WAVEHDR *header)
{
    EnterCriticalSection(&lock);
    w1_mixer_render(&mixer, (int16_t *)header->lpData, FRAMES);
    LeaveCriticalSection(&lock);
    waveOutWrite(device, header, sizeof *header);
}

static DWORD WINAPI pump_audio(LPVOID unused)
{
    (void)unused;
    while (running) {
        WaitForSingleObject(wake, 100);
        for (unsigned i = 0; i < BUFFERS && running; ++i)
            if (headers[i].dwFlags & WHDR_DONE) queue_buffer(&headers[i]);
    }
    return 0;
}

static void release_device(void)
{
    waveOutReset(device);
    for (unsigned i = 0; i < BUFFERS; ++i)
        if (headers[i].dwFlags & WHDR_PREPARED) waveOutUnprepareHeader(device, &headers[i], sizeof headers[i]);
    waveOutClose(device);
    CloseHandle(wake);
    wake = NULL;
    DeleteCriticalSection(&lock);
}

static int open_device(void)
{
    WAVEFORMATEX format = {0};
    if (device_state) return device_state > 0;
    device_state = -1;
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = 1;
    format.nSamplesPerSec = W1_MIX_RATE;
    format.wBitsPerSample = 16;
    format.nBlockAlign = 2;
    format.nAvgBytesPerSec = W1_MIX_RATE * 2;
    wake = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (!wake) return 0;
    if (waveOutOpen(&device, WAVE_MAPPER, &format, (DWORD_PTR)wake, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        CloseHandle(wake);
        wake = NULL;
        return 0;
    }
    InitializeCriticalSection(&lock);
    w1_mixer_reset(&mixer);
    for (unsigned i = 0; i < BUFFERS; ++i) {
        headers[i].lpData = (LPSTR)buffers[i];
        headers[i].dwBufferLength = sizeof buffers[i];
        headers[i].dwFlags = 0;
        waveOutPrepareHeader(device, &headers[i], sizeof headers[i]);
    }
    running = 1;
    for (unsigned i = 0; i < BUFFERS; ++i) queue_buffer(&headers[i]);
    pump = CreateThread(NULL, 0, pump_audio, NULL, 0, NULL);
    if (!pump) {
        running = 0;
        release_device();
        return 0;
    }
    device_state = 1;
    return 1;
}

static unsigned wave_rate(const uint8_t *wave)
{
    return (unsigned)wave[24] | (unsigned)wave[25] << 8 | (unsigned)wave[26] << 16;
}

void w1_play_board_sounds(void)
{
    static uint8_t *waves[W1_SOUND_COUNT];
    static size_t sizes[W1_SOUND_COUNT];
    static uint8_t tried[W1_SOUND_COUNT];
    int alert = w1_take_board_alert();
    int sound = w1_take_board_sound();
    if (sound >= W1_SOUND_COUNT) sound = -1;
    if (!w1_board_sound_on()) {
        if (device_state > 0) {
            EnterCriticalSection(&lock);
            w1_mixer_stop(&mixer);
            LeaveCriticalSection(&lock);
        }
        return;
    }
    if ((!alert && sound < 0) || !open_device()) return;
    if (sound >= 0 && !tried[sound]) {
        tried[sound] = 1;
        sizes[sound] = w1_render_sound_wave(w1_board_sound_folder(), (W1Sound)sound, &waves[sound]);
    }
    EnterCriticalSection(&lock);
    if (alert) w1_tune_queue(&mixer.tune, w1_feedback_tone, 1, 2); /* 1224:0004 */
    if (sound >= 0 && waves[sound] && sizes[sound] > HEADER_BYTES)
        w1_mixer_play(&mixer, waves[sound] + HEADER_BYTES, (uint32_t)(sizes[sound] - HEADER_BYTES),
                      wave_rate(waves[sound]));
    LeaveCriticalSection(&lock);
}

void w1_close_board_sounds(void)
{
    if (device_state <= 0) return;
    running = 0;
    SetEvent(wake);
    WaitForSingleObject(pump, 2000);
    CloseHandle(pump);
    pump = NULL;
    release_device();
    device_state = 0;
}
