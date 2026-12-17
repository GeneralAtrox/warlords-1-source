/* 1260:0053..013B: the original's command-line switch loop. */
#include "game_board.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

W1LaunchSwitches w1_launch_switches;

const char *const w1_launch_help[6] = {
    "'e' switches on EGA mode",
    "'v' switches on VGA mode",
    "'x' switches off the mouse",
    "'s' switches off the sound",
    "'l' switches on low memory mode (hard disk users)",
    "'w' makes 'war' sound memory resident"
};

int w1_parse_launch_switches(int argc, char **argv, W1LaunchSwitches *switches)
{
    int matched = 0;
    for (int i = 1; i < argc; ++i) {
        const char *at = argv[i];
        if (strcmp(at, "--ai-only") == 0) {
            switches->ai_only = 1;
            ++matched;
            continue;
        }
        if (strcmp(at, "--headless") == 0) {
            switches->headless = 1;
            ++matched;
            continue;
        }
        if (strcmp(at, "--ai-turns") == 0 && i + 1 < argc) {
            int n = atoi(argv[++i]);
            if (n > 0) switches->ai_turns = n;
            ++matched;
            continue;
        }
        if (strcmp(at, "--seed") == 0 && i + 1 < argc) {
            switches->seed = (uint16_t)strtoul(argv[++i], NULL, 10);
            switches->have_seed = 1;
            ++matched;
            continue;
        }
        while (*at == '-' || *at == '/') ++at;
        switch (tolower((unsigned char)*at)) {
        case 'e': switches->ega = 1; break;
        case 'v': break; /* already the default: VGA is detected */
        case 'x': switches->mouse_off = 1; break;
        case 's': switches->sound_off = !switches->sound_off; break; /* 1698:0026 toggles */
        case 'l': switches->low_memory = 1; break;
        case 'w': switches->war_resident = 1; break;
        case 't': switches->extra_tough = 1; break; /* undocumented */
        default: continue;
        }
        ++matched;
    }
    return matched;
}
