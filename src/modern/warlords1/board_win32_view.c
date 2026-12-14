/* Board picture conversion and window geometry for the Windows frontend. */
#include "board_win32.h"
#include <string.h>

/* A plane nibble describes four consecutive pixels, most significant bit first.
 * Windows stores the first of four packed palette indices in the low byte. */
static const uint32_t expanded_nibble[16] = {
    0x00000000, 0x01000000, 0x00010000, 0x01010000,
    0x00000100, 0x01000100, 0x00010100, 0x01010100,
    0x00000001, 0x01000001, 0x00010001, 0x01010001,
    0x00000101, 0x01000101, 0x00010101, 0x01010101
};

void w1_win32_convert_frame(const W1Picture *frame, uint8_t *output)
{
    for (unsigned y = 0; y < 200; ++y) {
        size_t row = (size_t)y * frame->stride;
        for (unsigned column = 0; column < 80; ++column) {
            size_t index = row + column;
            uint8_t a = frame->planes[0][index], b = frame->planes[1][index];
            uint8_t c = frame->planes[2][index], d = frame->planes[3][index];
            uint32_t first = expanded_nibble[a >> 4] | (expanded_nibble[b >> 4] << 1) |
                             (expanded_nibble[c >> 4] << 2) | (expanded_nibble[d >> 4] << 3);
            uint32_t last = expanded_nibble[a & 15] | (expanded_nibble[b & 15] << 1) |
                            (expanded_nibble[c & 15] << 2) | (expanded_nibble[d & 15] << 3);
            memcpy(output, &first, sizeof(first));
            memcpy(output + 4, &last, sizeof(last));
            output += 8;
        }
    }
}

/* The DOS display's 640 by 200 pixels fill a 4:3 monitor. Keep that aspect
 * ratio when the window is resized and when converting mouse coordinates. */
RECT w1_win32_board_area(HWND window)
{
    RECT area;
    int width, height;
    GetClientRect(window, &area);
    width = area.right;
    height = area.bottom;
    if ((int64_t)width * 3 > (int64_t)height * 4)
        width = height * 4 / 3;
    else
        height = width * 3 / 4;
    area.left = (area.right - width) / 2;
    area.top = (area.bottom - height) / 2;
    area.right = area.left + width;
    area.bottom = area.top + height;
    return area;
}

uint32_t w1_win32_bios_ticks(void)
{
    SYSTEMTIME time;
    GetLocalTime(&time);
    uint32_t ms = (((uint32_t)time.wHour * 60 + time.wMinute) * 60 + time.wSecond) * 1000 + time.wMilliseconds;
    return (uint32_t)((uint64_t)ms * 1193182 / 65536000);
}
