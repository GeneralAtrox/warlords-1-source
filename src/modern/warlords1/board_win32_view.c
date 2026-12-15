/* Board picture conversion, window geometry and the display modes of the Windows frontend. */
#include "modern_ui.h"
#include "army.h"
#include <stdlib.h>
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
    for (unsigned y = 0; y < frame->height; ++y) {
        size_t row = (size_t)y * frame->stride;
        for (unsigned column = 0; column < frame->width / 8u; ++column) {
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
RECT w1_fit_board(int width, int height)
{
    RECT area = {0, 0, width, height};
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

RECT w1_win32_board_area(HWND window)
{
    RECT client;
    GetClientRect(window, &client);
    return w1_fit_board(client.right, client.bottom);
}

uint32_t w1_win32_bios_ticks(void)
{
    SYSTEMTIME time;
    GetLocalTime(&time);
    uint32_t ms = (((uint32_t)time.wHour * 60 + time.wMinute) * 60 + time.wSecond) * 1000 + time.wMilliseconds;
    return (uint32_t)((uint64_t)ms * 1193182 / 65536000);
}

static const char *const mode_words[W1_UI_MODE_COUNT] = {"original", "modern", "widescreen"};
static int current_mode = -1, mode_from_environment;

static int settings_path(char path[MAX_PATH])
{
    static const char name[] = "warlords-display.ini";
    DWORD length = GetModuleFileNameA(NULL, path, MAX_PATH);
    while (length && path[length - 1] != '\\') --length;
    if (!length || length + sizeof name > MAX_PATH) return 0;
    memcpy(path + length, name, sizeof name);
    return 1;
}

/* W1_UI_MODE names the mode for a test run and is not saved. Otherwise the last choice counts,
 * and a first run fills the window. */
enum W1UiMode w1_ui_mode(void)
{
    char word[16] = "", path[MAX_PATH];
    if (current_mode >= 0) return (enum W1UiMode)current_mode;
    DWORD length = GetEnvironmentVariableA("W1_UI_MODE", word, sizeof word);
    mode_from_environment = length > 0 && length < sizeof word;
    if (!mode_from_environment && settings_path(path))
        GetPrivateProfileStringA("display", "mode", "", word, sizeof word, path);
    current_mode = W1_UI_WIDESCREEN;
    for (int i = 0; i < W1_UI_MODE_COUNT; ++i)
        if (!_stricmp(word, mode_words[i])) current_mode = i;
    return (enum W1UiMode)current_mode;
}

void w1_set_ui_mode(enum W1UiMode mode)
{
    char path[MAX_PATH];
    w1_ui_mode();
    w1_display_menu_open = 0;
    current_mode = mode;
    if (!mode_from_environment && settings_path(path))
        WritePrivateProfileStringA("display", "mode", mode_words[mode], path);
}

uint32_t w1_ui_color(const W1GameBoard *board, unsigned index)
{
    W1VgaColor c = board->palette[index < 8 ? index : index + 8];
    uint32_t red = (uint32_t)(c.red << 2 | c.red >> 4) & 255, green = (uint32_t)(c.green << 2 | c.green >> 4) & 255;
    return red << 16 | green << 8 | ((uint32_t)(c.blue << 2 | c.blue >> 4) & 255);
}

/* The source pixels under one window pixel. weight is the first one's share of 256 when two meet. */
typedef struct { int first, last, weight; } Span;

static Span span_of(int at, int target, int source, int point)
{
    int64_t from = (int64_t)at * source * 256 / target, to = (int64_t)(at + 1) * source * 256 / target;
    Span span = {(int)(from >> 8), (int)(from >> 8), 256};
    if (point) span.first = span.last = (int)((2 * (int64_t)at + 1) * source / (2 * (int64_t)target));
    if (point || to <= from + 1) return span;
    span.last = (int)((to - 1) >> 8);
    if (span.last == span.first + 1) span.weight = (int)((((int64_t)span.last << 8) - from) * 256 / (to - from));
    return span;
}

static uint32_t mix(uint32_t a, uint32_t b, int weight)
{
    uint32_t w = (uint32_t)weight, v = 256 - w;
    return (((a & 0xFF00FF) * w + (b & 0xFF00FF) * v) >> 8 & 0xFF00FF) |
           (((a & 0x00FF00) * w + (b & 0x00FF00) * v) >> 8 & 0x00FF00);
}

/* The plain average of a run of colours, step apart: only a window smaller than 640x200 needs it. */
static uint32_t average(const uint32_t *color, int count, int step)
{
    uint32_t red = 0, green = 0, blue = 0, n = (uint32_t)count;
    for (int i = 0; i < count; ++i, color += step) {
        red += *color >> 16 & 255;
        green += *color >> 8 & 255;
        blue += *color & 255;
    }
    return red / n << 16 | green / n << 8 | blue / n;
}

/* Draw part of an indexed picture over the rectangle at, inside clip. Each window pixel takes the
 * area average of the DOS pixels under it, so every DOS pixel keeps its exact 1:2.4 shape with sharp
 * edges. With point set it takes the one at its centre, as the window's plain stretch always has. */
void w1_ui_blit(const W1Surface *to, const RECT *at, const RECT *clip, const uint8_t *pixels, int stride,
                const W1Rectangle *from, const uint32_t palette[16], int point)
{
    int width = at->right - at->left, height = at->bottom - at->top;
    RECT shown, whole = {0, 0, to->width, to->height};
    if (width <= 0 || height <= 0 || !IntersectRect(&shown, at, clip) || !IntersectRect(&shown, &shown, &whole)) return;
    int columns = shown.right - shown.left, row_of[2] = {-1, -1}, oldest = 0;
    Span *spans = malloc((size_t)columns * (sizeof *spans + 2 * sizeof(uint32_t)) + (size_t)from->width * sizeof(uint32_t));
    if (!spans) return;
    uint32_t *rows[2] = {(uint32_t *)(spans + columns), (uint32_t *)(spans + columns) + columns};
    uint32_t *colors = rows[1] + columns;
    for (int x = 0; x < columns; ++x) spans[x] = span_of(x + shown.left - at->left, width, from->width, point);
    for (int y = shown.top; y < shown.bottom; ++y) {
        uint32_t *out = to->pixels + (size_t)y * to->width + shown.left;
        Span line = span_of(y - at->top, height, from->height, point);
        int step = line.last - line.first > 1 ? (line.last - line.first) / 2 : 1, slot[2];
        for (int end = 0; end < 2; ++end) { /* Both source rows, scaled across; usually already at hand. */
            int row = end ? (line.last == line.first ? line.first : line.first + step) : line.first;
            slot[end] = row_of[0] == row ? 0 : row_of[1] == row ? 1 : -1;
            if (slot[end] >= 0) continue;
            slot[end] = end ? !slot[0] : oldest;
            oldest = !slot[end];
            row_of[slot[end]] = row;
            const uint8_t *source = pixels + (size_t)(from->y + row) * stride + from->x;
            for (int x = 0; x < from->width; ++x) colors[x] = palette[source[x] & 15];
            for (int x = 0; x < columns; ++x) {
                const Span *s = &spans[x];
                rows[slot[end]][x] = s->last == s->first ? colors[s->first] :
                    s->last == s->first + 1 ? mix(colors[s->first], colors[s->last], s->weight) :
                    average(colors + s->first, s->last - s->first + 1, 1);
            }
        }
        if (line.last == line.first) memcpy(out, rows[slot[0]], (size_t)columns * sizeof *out);
        else for (int x = 0; x < columns; ++x)
            out[x] = mix(rows[slot[0]][x], rows[slot[1]][x], line.last == line.first + 1 ? line.weight : 128);
    }
    free(spans);
}

static int across(const W1ModernLayout *layout, int x) { return x * layout->base_w / 640; }
static int down(const W1ModernLayout *layout, int y) { return y * layout->base_h / 200; }

/* Tiles that cover a length, where a sliver under a twentieth of a tile is not worth one. */
static int tiles_across(int length, int base, int share)
{
    return (length * share * 20 + base * 19 - 1) / (base * 20);
}

static void place_canvas(int *from, int *to, int low, int high, int size, int tiles, int at_end)
{
    int missing = high - low - size;
    if (missing > 0 && missing * tiles * 10 < size) size += missing; /* The sliver, under one percent. */
    *from = missing > 0 ? low + (high - low - size) / 2 : at_end ? high - size : low;
    *to = *from + size;
}

void w1_modern_layout(W1ModernLayout *l, int width, int height, enum W1UiMode mode)
{
    RECT fit = w1_fit_board(width, height);
    memset(l, 0, sizeof *l);
    l->base_w = fit.right - fit.left;
    l->base_h = fit.bottom - fit.top;
    l->area = fit;
    if (mode == W1_UI_WIDESCREEN) SetRect(&l->area, 0, 0, width, height);
    l->menu = l->panel = l->map = l->side = l->area;
    l->menu.bottom = l->menu.top + down(l, 5);
    l->panel.top = l->area.bottom - (l->base_h - down(l, 166));
    /* Letters take the largest whole scale at which two lines of text and three rows of buttons fit. */
    int high = (l->panel.bottom - l->panel.top) / 61, wide = (l->panel.right - l->panel.left) / 568;
    l->scale = high < wide ? high : wide;
    if (l->scale < 1) l->scale = 1;
    l->map.left += across(l, 8);
    l->map.top = l->side.top = l->menu.bottom;
    l->map.right -= l->base_w - across(l, 368);
    l->map.bottom = l->area.bottom - (l->base_h - down(l, 165));
    l->side.left = l->map.right;
    l->side.right -= l->base_w - across(l, 632);
    l->side.bottom = l->side.top + down(l, 165) - down(l, 5);
    int w = l->map.right - l->map.left, h = l->map.bottom - l->map.top;
    if (w <= 0 || h <= 0) return;
    l->camera = w1_modern_camera(tiles_across(w, l->base_w, 16), tiles_across(h, l->base_h, 10));
    const W1ModernCamera *c = &l->camera;
    int left, right, top, bottom;
    place_canvas(&left, &right, l->map.left, l->map.right, c->cols * l->base_w / 16, c->cols,
                 c->left && c->left + c->cols == W1_MAP_WIDTH);
    place_canvas(&top, &bottom, l->map.top, l->map.bottom, c->rows * l->base_h / 10, c->rows,
                 c->top && c->top + c->rows == W1_MAP_HEIGHT);
    SetRect(&l->canvas, left, top, right, bottom);
}

static RECT centred(RECT in, int width, int height)
{
    in.left += (in.right - in.left - width) / 2;
    in.top += (in.bottom - in.top - height) / 2;
    in.right = in.left + width;
    in.bottom = in.top + height;
    return in;
}

/* Where a dialog or picture lands: over the map, or over both windows when it spans them. */
RECT w1_modern_pane(const W1ModernLayout *l, const W1ModernScene *scene)
{
    RECT in = l->map;
    if (scene->pane_from.width > 360) in.right = l->side.right;
    return centred(in, across(l, scene->pane_from.width), down(l, scene->pane_from.height));
}

RECT w1_modern_picker_pane(const W1ModernLayout *l, const W1Rectangle *client)
{
    return centred(l->area, across(l, client->width), down(l, client->height));
}

RECT w1_modern_frame_panel(const W1ModernLayout *l)
{
    return centred(l->panel, across(l, 624), down(l, 32));
}

static void draw_pane(const W1Surface *to, const W1ModernLayout *l, RECT at, const uint8_t *pixels,
                      const W1Rectangle *from, const uint32_t palette[16])
{
    RECT border = at;
    InflateRect(&border, 4 * l->scale, 4 * l->scale);
    w1_modern_fill(to, border, W1_FACE);
    w1_modern_bevel(to, border, l->scale, 0);
    w1_ui_blit(to, &at, &at, pixels, 640, from, palette, 0);
}

static void draw_modern(const W1GameBoard *board, const W1Surface *to, const uint32_t palette[16])
{
    static const W1Rectangle side = {368, 5, 264, 160}, panel = {8, 167, 624, 32};
    W1ModernLayout l;
    W1ModernScene scene;
    w1_modern_layout(&l, to->width, to->height, w1_ui_mode());
    w1_modern_scene(board, &scene);
    w1_modern_fill(to, l.area, W1_FACE);
    w1_modern_fill(to, l.map, W1_INK);
    w1_modern_draw_map(to, &l, palette);
    w1_ui_blit(to, &l.side, &l.side, scene.clean, 640, &side, palette, 0);
    if (scene.marker) w1_modern_draw_marker(to, &l);
    RECT edge = {l.map.left - l.scale, l.map.top, l.map.right, l.map.bottom + l.scale};
    w1_modern_bevel(to, edge, l.scale, 1);
    if (scene.overlay) {
        RECT windows = {l.map.left, l.map.top, l.side.right, l.map.bottom};
        if (scene.pane_from.width > 360) w1_modern_fill(to, windows, W1_INK); /* One picture over both windows. */
        else w1_modern_dim(to, l.map);
        draw_pane(to, &l, w1_modern_pane(&l, &scene), scene.clean, &scene.pane_from, palette);
    }
    if (scene.native_panel) {
        w1_modern_draw_panel(to, &l, &scene.model);
    } else {
        RECT at = w1_modern_frame_panel(&l);
        w1_modern_fill(to, l.panel, palette[3]);
        w1_ui_blit(to, &at, &at, scene.clean, 640, &panel, palette, 0);
        w1_modern_bevel(to, l.panel, l.scale, 1);
    }
    w1_modern_draw_menus(to, &l);
    if (scene.picker.width) {
        w1_modern_dim(to, l.area);
        draw_pane(to, &l, w1_modern_picker_pane(&l, &scene.picker), scene.frame, &scene.picker, palette);
    }
}

int w1_ui_render(const W1GameBoard *board, uint32_t *pixels, int width, int height)
{
    static uint8_t frame[640 * 200];
    static const W1Rectangle whole = {0, 0, 640, 200};
    W1Surface to = {pixels, width, height};
    uint32_t palette[16];
    if (width <= 0 || height <= 0 || board->frame.width != 640 || board->frame.height != 200) return 0;
    memset(pixels, 0, (size_t)width * height * sizeof *pixels);
    for (unsigned i = 0; i < 16; ++i) palette[i] = w1_ui_color(board, i);
    if (w1_ui_mode() != W1_UI_ORIGINAL && width >= 160 && height >= 120 && w1_modern_available(board)) {
        draw_modern(board, &to, palette);
        return 1;
    }
    RECT area = w1_fit_board(width, height);
    w1_win32_convert_frame(&board->frame, frame);
    w1_ui_blit(&to, &area, &area, frame, 640, &whole, palette, w1_ui_mode() == W1_UI_ORIGINAL);
    return 1;
}

void w1_ui_paint(const W1GameBoard *board, HWND window, HDC dc)
{
    static uint32_t *pixels;
    static size_t capacity;
    BITMAPINFO info = {0};
    RECT client;
    GetClientRect(window, &client);
    size_t size = (size_t)client.right * client.bottom;
    if (size > capacity) {
        uint32_t *grown = realloc(pixels, size * sizeof *pixels);
        if (!grown) return;
        pixels = grown;
        capacity = size;
    }
    if (!size || !w1_ui_render(board, pixels, client.right, client.bottom)) return;
    info.bmiHeader.biSize = sizeof info.bmiHeader;
    info.bmiHeader.biWidth = client.right;
    info.bmiHeader.biHeight = -client.bottom;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    SetDIBitsToDevice(dc, 0, 0, client.right, client.bottom, 0, 0, 0, client.bottom, pixels, &info, DIB_RGB_COLORS);
}

int w1_ui_key(HWND window, UINT message, WPARAM key, LPARAM data)
{
    if (w1_display_menu_open && message == WM_SYSKEYDOWN && (data & (1L << 29))) {
        w1_display_menu_open = 0;
        InvalidateRect(window, NULL, FALSE);
        return 0;
    }
    if (message != WM_KEYDOWN || (key != VK_F11 && !(key == VK_ESCAPE && w1_display_menu_open))) return 0;
    if (key == VK_ESCAPE) {
        w1_display_menu_open = 0;
    } else if (!(data & (1L << 30))) {
        if (GetCapture() == window) ReleaseCapture(); /* A menu held open by the mouse closes first. */
        w1_set_ui_mode((enum W1UiMode)((w1_ui_mode() + 1) % W1_UI_MODE_COUNT));
    }
    InvalidateRect(window, NULL, FALSE);
    return 1;
}

/* Windows would otherwise scale the finished picture and blur it. The newer call is looked up by
 * name, so the program still starts on a Windows without it. */
void w1_enable_dpi_awareness(void)
{
    typedef BOOL (WINAPI *SetContext)(HANDLE);
    HMODULE user = GetModuleHandleA("user32.dll");
    SetContext set = user ? (SetContext)(void *)GetProcAddress(user, "SetProcessDpiAwarenessContext") : NULL;
    if (!set || !set((HANDLE)(LONG_PTR)-4)) SetProcessDPIAware(); /* -4: per monitor, version 2. */
}

void w1_size_board_window(HWND window)
{
    MONITORINFO monitor = {sizeof monitor};
    RECT outer, client;
    GetWindowRect(window, &outer);
    GetClientRect(window, &client);
    if (!GetMonitorInfoA(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor)) return;
    int border_w = outer.right - outer.left - client.right, border_h = outer.bottom - outer.top - client.bottom;
    int room_w = monitor.rcWork.right - monitor.rcWork.left, room_h = monitor.rcWork.bottom - monitor.rcWork.top;
    int width = 1280;
    if (width > room_w - border_w) width = room_w - border_w;
    if (width * 3 / 4 > room_h - border_h) width = (room_h - border_h) * 4 / 3;
    int outer_w = width + border_w, outer_h = width * 3 / 4 + border_h;
    SetWindowPos(window, NULL, monitor.rcWork.left + (room_w - outer_w) / 2, monitor.rcWork.top + (room_h - outer_h) / 2,
                 outer_w, outer_h, SWP_NOZORDER | SWP_NOACTIVATE);
}
