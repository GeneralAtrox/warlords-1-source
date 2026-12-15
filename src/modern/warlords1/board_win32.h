#ifndef WARLORDS1_BOARD_WIN32_H
#define WARLORDS1_BOARD_WIN32_H
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "game_board.h"

/* How the window shows the game. The choice is kept beside the executable. */
enum W1UiMode { W1_UI_ORIGINAL, W1_UI_MODERN, W1_UI_WIDESCREEN, W1_UI_MODE_COUNT };
enum W1UiMode w1_ui_mode(void);
void w1_set_ui_mode(enum W1UiMode mode);

/* A picture's four planes as 8-bit palette indices, width/8*8 to a row. */
void w1_win32_convert_frame(const W1Picture *frame, uint8_t *output);
/* The 4:3 part of the window's client area that shows the 640x200 board. */
RECT w1_win32_board_area(HWND window);
RECT w1_fit_board(int width, int height);
/* The local time in BIOS ticks (18.2 per second). */
uint32_t w1_win32_bios_ticks(void);

/* Draw the game in the current mode: into a BGRA picture, or into the window. */
int w1_ui_render(const W1GameBoard *board, uint32_t *pixels, int width, int height);
void w1_ui_paint(const W1GameBoard *board, HWND window, HDC dc);
/* Pointer input of the modern modes; returns 1 when the window must be redrawn. */
int w1_ui_pointer(W1GameBoard *board, HWND window, int x, int y, enum W1MenuPointerEvent event,
                  unsigned buttons, int inspect);
/* F11 changes the mode and Esc closes the Display menu; returns 1 when the key was one of them. */
int w1_ui_key(HWND window, UINT message, WPARAM key, LPARAM data);
void w1_enable_dpi_awareness(void);
/* Open at 1280x960, or at the largest 4:3 size the work area holds. */
void w1_size_board_window(HWND window);

#endif
