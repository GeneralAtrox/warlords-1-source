#ifndef WARLORDS1_BOARD_WIN32_H
#define WARLORDS1_BOARD_WIN32_H
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "game_board.h"

/* The board's four planes as 8-bit palette indices for a 640x200 DIB. */
void w1_win32_convert_frame(const W1Picture *frame, uint8_t *output);
/* The 4:3 part of the window's client area that shows the 640x200 board. */
RECT w1_win32_board_area(HWND window);
/* The local time in BIOS ticks (18.2 per second). */
uint32_t w1_win32_bios_ticks(void);

#endif
