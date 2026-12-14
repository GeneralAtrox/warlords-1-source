#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <string.h>
#include "sound_win32.h"
#include "game_board.h"
#include "war_report.h"

typedef struct {
    BITMAPINFOHEADER header;
    RGBQUAD colors[256];
} BoardBitmap;

static unsigned board_alt_shortcut(WPARAM key)
{
    static const char letters[] = "AGCRHVTMOLS";
    static const unsigned codes[] = {0x11e, 0x122, 0x12e, 0x113, 0x123, 0x12f, 0x114, 0x132, 0x118, 0x126, 0x11f};
    const char *at = key && key < 128 ? strchr(letters, (int)key) : NULL;
    return at ? codes[at - letters] : 0;
}

static BoardBitmap bitmap;
static uint8_t pixels[640 * 200];
static int alt_held;

/* A plane nibble describes four consecutive pixels, most significant bit first.
 * Windows stores the first of four packed palette indices in the low byte. */
static const uint32_t expanded_nibble[16] = {
    0x00000000, 0x01000000, 0x00010000, 0x01010000,
    0x00000100, 0x01000100, 0x00010100, 0x01010100,
    0x00000001, 0x01000001, 0x00010001, 0x01010001,
    0x00000101, 0x01000101, 0x00010101, 0x01010101
};

static void convert_board_frame(const W1Picture *frame, uint8_t *output)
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

static void update_bitmap(const W1GameBoard *board)
{
    w1_play_board_sounds();
    for (int i = 0; i < 16; ++i) {
        W1VgaColor color = board->palette[i < 8 ? i : i + 8];
        bitmap.colors[i].rgbRed = (BYTE)((color.red << 2) | (color.red >> 4));
        bitmap.colors[i].rgbGreen = (BYTE)((color.green << 2) | (color.green >> 4));
        bitmap.colors[i].rgbBlue = (BYTE)((color.blue << 2) | (color.blue >> 4));
    }
    convert_board_frame(&board->frame, pixels);
}

static void present_observed_frame(const W1GameBoard *board, void *context)
{
    HWND window = (HWND)context;
    update_bitmap(board);
    InvalidateRect(window, NULL, FALSE);
    UpdateWindow(window);
}

void w1_present_focus_step(W1GameBoard *board)
{
    if (!board->present) return;
    board->present(board, board->display);
    Sleep(29); /* Two refreshes at the DOS display's approximately 70 Hz. */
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

/* While the computer sides move the pointer is hidden, as 17F0:04C6 hides the original's. */
static void sync_pointer(HWND window)
{
    static int hidden;
    POINT at;
    if (hidden == w1_board_computer_turn_active() || !GetCursorPos(&at)) return;
    hidden ^= 1;
    if (WindowFromPoint(at) == window)
        SendMessage(window, WM_SETCURSOR, (WPARAM)window, MAKELPARAM(HTCLIENT, WM_MOUSEMOVE));
}

static void paint_board(HWND window, HDC dc)
{
    RECT client, area = board_area(window);
    sync_pointer(window);
    GetClientRect(window, &client);
    FillRect(dc, &client, (HBRUSH)GetStockObject(BLACK_BRUSH));
    StretchDIBits(dc, area.left, area.top, area.right - area.left, area.bottom - area.top,
                  0, 0, 640, 200, pixels, (const BITMAPINFO *)&bitmap, DIB_RGB_COLORS, SRCCOPY);
}

static uint32_t bios_ticks(void)
{
    SYSTEMTIME time;
    GetLocalTime(&time);
    uint32_t ms = (((uint32_t)time.wHour * 60 + time.wMinute) * 60 + time.wSecond) * 1000 + time.wMilliseconds;
    return (uint32_t)((uint64_t)ms * 1193182 / 65536000);
}

static int waiting_for_battle_input;
static int battle_dismissed;

static int poll_battle_input(void *context)
{
    HWND window = (HWND)context;
    MSG msg;
    if (PeekMessage(&msg,window,WM_CLOSE,WM_CLOSE,PM_NOREMOVE)) return 1;
    if (battle_dismissed) return 1;
    if (PeekMessage(&msg,window,WM_KEYDOWN,WM_KEYDOWN,PM_REMOVE) ||
        PeekMessage(&msg,window,WM_SYSKEYDOWN,WM_SYSKEYDOWN,PM_REMOVE) ||
        PeekMessage(&msg,window,WM_LBUTTONDOWN,WM_LBUTTONDOWN,PM_REMOVE) ||
        PeekMessage(&msg,window,WM_RBUTTONDOWN,WM_RBUTTONDOWN,PM_REMOVE)) {
        if (msg.message == WM_QUIT) PostQuitMessage((int)msg.wParam);
        return 1;
    }
    Sleep(5);
    return 0;
}

static void wait_battle_message(const W1GameBoard *board, int16_t ticks)
{
    waiting_for_battle_input = 1;
    battle_dismissed = 0;
    w1_wait_for_input_or_timeout(ticks,bios_ticks,poll_battle_input,NULL,board->display);
    waiting_for_battle_input = 0;
}

static void sample_pick(W1GameBoard *board, int alt)
{
    board->pick.ticks = bios_ticks();
    board->shift_down = GetKeyState(VK_SHIFT) < 0;
    board->pick.alt_down = alt || GetKeyState(VK_MENU) < 0;
}

static LRESULT CALLBACK board_proc(HWND window, UINT message, WPARAM key, LPARAM data)
{
    W1GameBoard *board = (W1GameBoard *)GetWindowLongPtr(window, GWLP_USERDATA);
    if (waiting_for_battle_input && message == WM_TIMER) return 0;
    if (waiting_for_battle_input && (message == WM_KEYDOWN || message == WM_SYSKEYDOWN ||
        message == WM_CHAR || message == WM_SYSCHAR || message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN)) {
        battle_dismissed = 1;
        return 0;
    }
    if (message == WM_NCCREATE) {
        board = (W1GameBoard *)((CREATESTRUCT *)data)->lpCreateParams;
        SetWindowLongPtr(window, GWLP_USERDATA, (LONG_PTR)board);
        board->present = present_observed_frame;
        board->wait_message = wait_battle_message;
        board->display = window;
    } else if (message == WM_PAINT) {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(window, &paint);
        paint_board(window, dc);
        EndPaint(window, &paint);
        return 0;
    } else if (message == WM_PRINTCLIENT || (message == WM_PRINT && (data & PRF_CLIENT))) {
        paint_board(window, (HDC)key);
        return 0;
    } else if (board && w1_picker_is_saving(board) && message == WM_CHAR) {
        w1_picker_key(board, (unsigned)key);
        present_observed_frame(board, window);
        return 0;
    } else if (board && w1_picker_is_saving(board) && message == WM_KEYDOWN) {
        unsigned scan = (data >> 16) & 0xff;
        if (key == VK_HOME || key == VK_END || key == VK_LEFT || key == VK_RIGHT ||
            key == VK_DELETE || key == VK_UP || key == VK_DOWN) {
            w1_picker_key(board, 0x100 + scan);
            present_observed_frame(board, window);
        }
        return 0; /* TranslateMessage supplies printable characters and Enter. */
    } else if (board && board->picker &&
               (message == WM_KEYDOWN || message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK)) {
        if (message == WM_KEYDOWN) {
            if (data & (1L << 30)) return 0;
            unsigned choice = key >= VK_NUMPAD1 && key <= VK_NUMPAD8 ? (unsigned)('1' + key - VK_NUMPAD1) : (unsigned)key;
            w1_picker_key(board, choice);
        } else {
            RECT area = board_area(window);
            if (area.right > area.left && area.bottom > area.top)
                w1_picker_click(board, ((short)LOWORD(data) - area.left) * 640 / (area.right - area.left),
                                ((short)HIWORD(data) - area.top) * 200 / (area.bottom - area.top));
        }
        if (board->finished) DestroyWindow(window);
        else present_observed_frame(board, window);
        return 0;
    } else if (board && board->picker && (message == WM_CHAR || message == WM_TIMER ||
               message == WM_SYSCHAR || message == WM_RBUTTONDOWN || message == WM_SYSKEYDOWN)) {
        return 0;
    } else if (message == WM_SETCURSOR && LOWORD(data) == HTCLIENT && w1_board_computer_turn_active()) {
        SetCursor(NULL);
        return TRUE;
    } else if (message == WM_KILLFOCUS) {
        alt_held = 0;
        if (board) board->mouse_present = 0;
    } else if ((message == WM_SYSKEYDOWN || message == WM_SYSKEYUP) && key == VK_MENU) {
        alt_held = message == WM_SYSKEYDOWN;
        return 0;
    } else if (message == WM_CAPTURECHANGED && board) {
        if (w1_board_menu_pointer(board, 0, 0, W1_MENU_CANCEL))
            present_observed_frame(board, window);
        return 0;
    } else if (board && (message == WM_MOUSEMOVE || message == WM_LBUTTONUP || message == WM_RBUTTONUP ||
               message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK || message == WM_MBUTTONDOWN || message == WM_RBUTTONDOWN)) {
        RECT area = board_area(window);
        int w = area.right - area.left, h = area.bottom - area.top;
        if (w <= 0 || h <= 0) return 0;
        int cx = (short)LOWORD(data), cy = (short)HIWORD(data);
        int x = cx < area.left ? -1 : (cx - area.left) * 640 / w;
        int y = cy < area.top ? -1 : (cy - area.top) * 200 / h;
        board->pointer_x = x;
        board->pointer_y = y;
        board->mouse_present = x >= 0 && x < 640 && y >= 0 && y < 200;
        enum W1MenuPointerEvent event = message == WM_MOUSEMOVE ? W1_MENU_MOVE :
            message == WM_LBUTTONUP || message == WM_RBUTTONUP ? W1_MENU_RELEASE : W1_MENU_PRESS;
        if (!board->picker && w1_board_menu_pointer(board, x, y, event)) {
            if (event == W1_MENU_PRESS) SetCapture(window);
            if (event == W1_MENU_RELEASE && GetCapture() == window) ReleaseCapture();
            if (board->finished) DestroyWindow(window);
            else present_observed_frame(board, window);
        } else if (event == W1_MENU_PRESS) {
            unsigned buttons = ((key & MK_LBUTTON) ? 1 : 0) |
                               ((key & MK_RBUTTON) ? 2 : 0) |
                               ((key & MK_MBUTTON) ? 4 : 0);
            sample_pick(board, alt_held);
            if (w1_board_click(board, x, y, buttons, board->pick.alt_down, (key & MK_SHIFT) != 0)) {
                if (board->finished) DestroyWindow(window);
                else present_observed_frame(board, window);
            }
        }
        return 0;
    } else if (message == WM_SYSKEYDOWN && board_alt_shortcut(key) &&
               (data & (1L << 29)) && board) {
        unsigned command = board_alt_shortcut(key);
        if (!(data & (1L << 30)) && !w1_board_prompt_active() && w1_board_answer(board, command)) {
            update_bitmap(board);
            InvalidateRect(window, NULL, FALSE);
        }
        return 0;
    } else if (message == WM_SYSKEYDOWN && key == 'E' && (data & (1L << 29)) && board) {
        if (!(data & (1L << 30)) && w1_board_end_turn(board)) {
            update_bitmap(board);
            InvalidateRect(window, NULL, FALSE);
        }
        return 0;
    } else if (message == WM_SYSCHAR && (key == 'e' || key == 'E' || board_alt_shortcut(key & ~32u))) {
        return 0;
    } else if ((message == WM_CHAR || (message == WM_SYSCHAR &&
               (key == '+' || key == '=' || key == '*'))) && board) {
        sample_pick(board, alt_held || (message == WM_SYSCHAR && (data & (1L << 29))));
        if (key == 9 && w1_board_uses_dialog_focus() && GetKeyState(VK_SHIFT) < 0)
            key = 0x10f;
        if (w1_board_answer(board, (unsigned)key)) {
            if (board->finished) { DestroyWindow(window); return 0; }
            update_bitmap(board);
            InvalidateRect(window, NULL, FALSE);
        }
        return 0;
    } else if ((message == WM_KEYDOWN || (message == WM_SYSKEYDOWN &&
               (key == VK_F9 || key == VK_F10))) && board) {
        sample_pick(board, alt_held || (message == WM_SYSKEYDOWN && (data & (1L << 29))));
        if (w1_board_naming_hero() && key == VK_ESCAPE) return 0; /* WM_CHAR cancels the edit. */
        if (w1_board_uses_dialog_focus() && (key == VK_UP || key == VK_DOWN ||
            key == VK_LEFT || key == VK_RIGHT)) {
            w1_board_answer(board, 0x100 + ((data >> 16) & 0xff));
            present_observed_frame(board, window);
            return 0;
        }
        if (w1_board_naming_hero() && (key == VK_HOME || key == VK_END || key == VK_LEFT ||
            key == VK_RIGHT || key == VK_DELETE || key == VK_UP || key == VK_DOWN)) {
            w1_board_answer(board, 0x100 + ((data >> 16) & 0xff));
            present_observed_frame(board, window);
            return 0;
        }
        static const unsigned keypad[9] = {5,4,3,6,8,2,7,0,1};
        if (key >= VK_F1 && key <= VK_F8) {
            if (!(data & (1L << 30)) && w1_board_answer(board, (unsigned)(0x13b + key-VK_F1))) {
                update_bitmap(board);
                InvalidateRect(window, NULL, FALSE);
            }
            return 0;
        }
        if (key == VK_F9) {
            if (w1_board_answer(board, 0x143)) present_observed_frame(board, window);
            return 0;
        }
        if (key == VK_HOME || key == VK_END || key == VK_PRIOR || key == VK_NEXT) {
            unsigned scan = key == VK_HOME ? 0x147 : key == VK_END ? 0x14f : key == VK_PRIOR ? 0x149 : 0x151;
            if (w1_board_answer(board, scan)) present_observed_frame(board, window);
            return 0;
        }
        if ((key != VK_ESCAPE || w1_board_menu_active()) && w1_board_prompt_active())
            return 0; /* TranslateMessage delivers text and Enter through WM_CHAR. */
        if (key >= VK_NUMPAD1 && key <= VK_NUMPAD9 && key != VK_NUMPAD5)
            w1_board_direction(board, keypad[key - VK_NUMPAD1]);
        else if (key == VK_UP || key == VK_RIGHT || key == VK_DOWN || key == VK_LEFT)
            w1_board_direction(board, key == VK_UP ? 0 : key == VK_RIGHT ? 2 : key == VK_DOWN ? 4 : 6);
        else if (key == VK_F10)
            w1_board_answer(board, 0x144);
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
    } else if (message == WM_TIMER && key == 1 && board) {
        if (w1_board_observe_turn(board) || w1_board_animate_selection(board)) {
            SetTimer(window, 1, 220, NULL); /* A full tick before the next computer side. */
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

int w1_slot_input_redirected(void)
{
    DWORD type = GetFileType(GetStdHandle(STD_INPUT_HANDLE));
    return type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE;
}

int w1_run_board_window(W1GameBoard *board)
{
    WNDCLASSA wc = {0};
    RECT size = {0, 0, 800, 600};
    DWORD style = WS_OVERLAPPEDWINDOW;
    MSG message;
    HWND window;
    int received;
    w1_calibrate_board_pick(board, bios_ticks);
    wc.lpfnWndProc = board_proc;
    wc.style = CS_DBLCLKS;
    wc.hInstance = GetModuleHandle(NULL);
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.lpszClassName = "Warlords1Board";
    if (!RegisterClassA(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        return 0;
    bitmap.header.biSize = sizeof(bitmap.header);
    bitmap.header.biWidth = 640;
    bitmap.header.biHeight = -200;
    bitmap.header.biPlanes = 1;
    bitmap.header.biBitCount = 8;
    bitmap.header.biCompression = BI_RGB;
    bitmap.header.biClrUsed = 16;
    update_bitmap(board);
    AdjustWindowRect(&size, style, FALSE);
    window = CreateWindowA(wc.lpszClassName, board->picker ? "Warlords - Load Game" : "Warlords - Illuria", style, CW_USEDEFAULT, CW_USEDEFAULT,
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
