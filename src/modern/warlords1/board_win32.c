#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "game_board.h"

typedef struct {
    BITMAPINFOHEADER header;
    RGBQUAD colors[256];
} BoardBitmap;

static BoardBitmap bitmap;
static uint8_t pixels[640 * 200];

static void update_bitmap(const W1GameBoard *board)
{
    unsigned x, y, plane;
    for (y = 0; y < 200; ++y) {
        for (x = 0; x < 640; ++x) {
            unsigned color = 0, mask = 0x80U >> (x % 8);
            for (plane = 0; plane < 4; ++plane)
                if (board->frame.planes[plane][y * board->frame.stride + x / 8] & mask)
                    color |= 1U << plane;
            pixels[y * 640 + x] = (uint8_t)color;
        }
    }
}

/* The DOS display's 640 by 200 pixels fill a 4:3 monitor. Keep that aspect
 * ratio when the window is resized and when converting mouse coordinates. */
static RECT board_area(HWND window)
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

static void paint_board(HWND window, HDC dc)
{
    RECT client, area = board_area(window);
    GetClientRect(window, &client);
    FillRect(dc, &client, (HBRUSH)GetStockObject(BLACK_BRUSH));
    StretchDIBits(dc, area.left, area.top, area.right - area.left, area.bottom - area.top,
                  0, 0, 640, 200, pixels, (const BITMAPINFO *)&bitmap, DIB_RGB_COLORS, SRCCOPY);
}

static LRESULT CALLBACK board_proc(HWND window, UINT message, WPARAM key, LPARAM data)
{
    W1GameBoard *board = (W1GameBoard *)GetWindowLongPtr(window, GWLP_USERDATA);
    if (message == WM_NCCREATE) {
        board = (W1GameBoard *)((CREATESTRUCT *)data)->lpCreateParams;
        SetWindowLongPtr(window, GWLP_USERDATA, (LONG_PTR)board);
    } else if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(window, &paint);
        paint_board(window, dc);
        EndPaint(window, &paint);
        return 0;
    } else if (message == WM_PRINTCLIENT || (message == WM_PRINT && (data & PRF_CLIENT))) {
        paint_board(window, (HDC)key);
        return 0;
    } else if (message == WM_SYSKEYDOWN && key == 'E' && (data & (1L << 29)) && board) {
        if (!(data & (1L << 30)) && w1_board_end_turn(board)) {
            update_bitmap(board);
            InvalidateRect(window, NULL, FALSE);
        }
        return 0;
    } else if (message == WM_SYSCHAR && (key == 'e' || key == 'E')) {
        return 0;
    } else if (message == WM_CHAR && board) {
        if (w1_board_answer(board, (unsigned)key)) {
            if (board->finished) { DestroyWindow(window); return 0; }
            update_bitmap(board);
            InvalidateRect(window, NULL, FALSE);
        }
        return 0;
    } else if (message == WM_KEYDOWN && board) {
        static const unsigned keypad[9] = {5,4,3,6,8,2,7,0,1};
        if ((key != VK_ESCAPE || w1_board_menu_active()) && w1_board_prompt_active())
            return 0; /* TranslateMessage delivers text and Enter through WM_CHAR. */
        if (key >= VK_NUMPAD1 && key <= VK_NUMPAD9 && key != VK_NUMPAD5)
            w1_board_direction(board, keypad[key - VK_NUMPAD1]);
        else if (key == VK_UP || key == VK_RIGHT || key == VK_DOWN || key == VK_LEFT)
            w1_board_direction(board, key == VK_UP ? 0 : key == VK_RIGHT ? 2 : key == VK_DOWN ? 4 : 6);
        else if (key == VK_F9 || key == VK_F10)
            w1_board_answer(board, key == VK_F9 ? '+' : '*');
        else if (key == VK_HOME)
            w1_center_on_capital(board);
        else if (key == VK_RETURN || key == VK_NUMPAD5)
            w1_board_select_focus(board, GetKeyState(VK_SHIFT) < 0);
        else if (key == VK_ESCAPE) {
            DestroyWindow(window);
            return 0;
        } else
            return DefWindowProc(window, message, key, data);
        update_bitmap(board);
        InvalidateRect(window, NULL, FALSE);
        return 0;
    } else if (message == WM_RBUTTONDOWN && board) {
        w1_board_deselect(board);
        update_bitmap(board);
        InvalidateRect(window, NULL, FALSE);
        return 0;
    } else if ((message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK) && board) {
        RECT area = board_area(window);
        int w = area.right - area.left, h = area.bottom - area.top;
        if (w > 0 && h > 0) {
            int x = ((short)LOWORD(data) - area.left) * 640 / w;
            int y = ((short)HIWORD(data) - area.top) * 200 / h;
            if (w1_board_click(board, x, y, message == WM_LBUTTONDBLCLK || GetKeyState(VK_MENU) < 0,
                               (key & MK_SHIFT) != 0)) {
                if (board->finished) { DestroyWindow(window); return 0; }
                update_bitmap(board);
                InvalidateRect(window, NULL, FALSE);
            }
        }
        return 0;
    } else if (message == WM_TIMER && key == 1 && board) {
        if (w1_board_observe_turn(board) || w1_board_animate_selection(board)) {
            update_bitmap(board);
            InvalidateRect(window, NULL, FALSE);
        }
        return 0;
    } else if (message == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(window, message, key, data);
}

int w1_run_board_window(W1GameBoard *board)
{
    WNDCLASSA wc = {0};
    RECT size = {0, 0, 800, 600};
    DWORD style = WS_OVERLAPPEDWINDOW;
    MSG message;
    HWND window;
    int i, received;
    wc.lpfnWndProc = board_proc;
    wc.style = CS_DBLCLKS;
    wc.hInstance = GetModuleHandle(NULL);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = "Warlords1Board";
    if (!RegisterClassA(&wc))
        return 0;
    bitmap.header.biSize = sizeof(bitmap.header);
    bitmap.header.biWidth = 640;
    bitmap.header.biHeight = -200;
    bitmap.header.biPlanes = 1;
    bitmap.header.biBitCount = 8;
    bitmap.header.biCompression = BI_RGB;
    bitmap.header.biClrUsed = 16;
    for (i = 0; i < 16; ++i) {
        W1VgaColor color = board->palette[i < 8 ? i : i + 8];
        bitmap.colors[i].rgbRed = (BYTE)((color.red << 2) | (color.red >> 4));
        bitmap.colors[i].rgbGreen = (BYTE)((color.green << 2) | (color.green >> 4));
        bitmap.colors[i].rgbBlue = (BYTE)((color.blue << 2) | (color.blue >> 4));
    }
    update_bitmap(board);
    AdjustWindowRect(&size, style, FALSE);
    window = CreateWindowA(wc.lpszClassName, "Warlords - Illuria", style, CW_USEDEFAULT, CW_USEDEFAULT,
                           size.right - size.left, size.bottom - size.top, NULL, NULL, wc.hInstance, board);
    if (!window)
        return 0;
    SetTimer(window, 1, 220, NULL);
    ShowWindow(window, SW_SHOWNORMAL);
    while ((received = GetMessage(&message, NULL, 0, 0)) > 0) {
        TranslateMessage(&message);
        DispatchMessage(&message);
    }
    return received == 0;
}
