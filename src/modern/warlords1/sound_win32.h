#ifndef WARLORDS1_SOUND_WIN32_H
#define WARLORDS1_SOUND_WIN32_H

/* Queue the board's pending feedback tone (through the speaker sequencer) and sampled effect,
 * if any, on the mixer. Alt+M stops everything that is sounding. */
void w1_play_board_sounds(void);
/* Stop the mixer thread and close the output device. */
void w1_close_board_sounds(void);

#endif
