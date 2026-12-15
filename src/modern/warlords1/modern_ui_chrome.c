/* The Modern UI's menus and panel, drawn at the window's own resolution with the game's letters. */
#include "board_internal.h"
#include "modern_ui.h"
#include <ctype.h>

enum { HEADING_DISPLAY = W1_DISPLAY_HEADING, HEADING_COUNT };

static const char *const headings[HEADING_COUNT] = {
    "About", "Game", "Orders", "Reports", "Heroes", "View", "Turn", "Display"
};
static const char *const mode_names[W1_UI_MODE_COUNT] = {"Original 4:3", "Modern 4:3", "Modern Widescreen"};
int w1_display_menu_open, w1_display_menu_row = -1;

void w1_modern_fill(const W1Surface *to, RECT at, uint32_t color)
{
    if (at.left < 0) at.left = 0;
    if (at.top < 0) at.top = 0;
    if (at.right > to->width) at.right = to->width;
    if (at.bottom > to->height) at.bottom = to->height;
    for (int y = at.top; y < at.bottom; ++y)
        for (int x = at.left; x < at.right; ++x) to->pixels[(size_t)y * to->width + x] = color;
}

/* A bevel just inside the rectangle: raised for buttons, sunken around windows. */
void w1_modern_bevel(const W1Surface *to, RECT at, int thickness, int sunken)
{
    uint32_t light = sunken ? W1_SHADE : W1_LIGHT, dark = sunken ? W1_LIGHT : W1_SHADE;
    for (int i = 0; i < thickness; ++i) {
        RECT top = {at.left + i, at.top + i, at.right - i, at.top + i + 1};
        RECT left = {at.left + i, at.top + i, at.left + i + 1, at.bottom - i};
        RECT bottom = {at.left + i, at.bottom - i - 1, at.right - i, at.bottom - i};
        RECT right = {at.right - i - 1, at.top + i, at.right - i, at.bottom - i};
        w1_modern_fill(to, top, light);
        w1_modern_fill(to, left, light);
        w1_modern_fill(to, bottom, dark);
        w1_modern_fill(to, right, dark);
    }
}

void w1_modern_dim(const W1Surface *to, RECT at)
{
    for (int y = at.top < 0 ? 0 : at.top; y < at.bottom && y < to->height; ++y)
        for (int x = at.left < 0 ? 0 : at.left; x < at.right && x < to->width; ++x) {
            uint32_t *pixel = &to->pixels[(size_t)y * to->width + x];
            *pixel = (*pixel >> 1) & 0x7F7F7F;
        }
}

/* The game's 8x8 letters with square pixels. The sheet's first style is ink on a plain cell. */
static void draw_text(const W1Surface *to, int x, int y, int scale, const char *text, size_t length, uint32_t ink)
{
    unsigned paper = w1_read_picture_pixel(&font_sheet, 0, 0);
    for (size_t i = 0; i < length && text[i]; ++i, x += 8 * scale) {
        unsigned c = (unsigned char)text[i], glyph = c >= 32 && c < 128 ? c - 32 : 0;
        for (unsigned row = 0; row < 8; ++row)
            for (unsigned column = 0; column < 8; ++column) {
                RECT dot = {x + (int)column * scale, y + (int)row * scale, 0, 0};
                if (w1_read_picture_pixel(&font_sheet, glyph % 32 * 8 + column, glyph / 32 * 8 + row) == paper) continue;
                dot.right = dot.left + scale;
                dot.bottom = dot.top + scale;
                w1_modern_fill(to, dot, ink);
            }
    }
}

/* The key named by the last brackets of a label: "End turn (Alt+E)", "Stop (Esc)", "Keep (N)". */
static unsigned shortcut_key(const char *label)
{
    const char *open = strrchr(label, '('), *close = open ? strchr(open, ')') : NULL;
    size_t length = close ? (size_t)(close - open - 1) : 0;
    if (length == 1) return (unsigned)tolower((unsigned char)open[1]);
    if (length == 5 && !memcmp(open + 1, "Alt+E", 5)) return 0x112;
    if (length == 5 && !memcmp(open + 1, "Enter", 5)) return 13;
    if (length == 3 && !memcmp(open + 1, "Esc", 3)) return 27;
    return 0;
}

typedef struct {
    W1ModernButton *buttons;
    int count, left, right, x, y, scale;
} ButtonRow;

static void add_button(ButtonRow *row, const char *label, size_t length)
{
    int k = row->scale, width = ((int)length + 1) * 8 * k;
    if (!length || row->count == W1_MODERN_BUTTONS || length >= sizeof row->buttons->label) return;
    if (row->x > row->left && row->x + width > row->right) {
        row->x = row->left;
        row->y += 14 * k;
    }
    W1ModernButton *button = &row->buttons[row->count++];
    memset(button, 0, sizeof *button);
    memcpy(button->label, label, length);
    button->key = shortcut_key(button->label);
    SetRect(&button->at, row->x, row->y, row->x + width, row->y + 12 * k);
    row->x += width + 4 * k;
}

/* One entry of actions[] can name several commands, parted by two or more spaces. */
static void add_actions(ButtonRow *row, const char *text)
{
    while (*text) {
        const char *end = strstr(text, "  ");
        size_t length = end ? (size_t)(end - text) : strlen(text);
        add_button(row, text, length);
        text += length;
        while (*text == ' ') ++text;
    }
}

int w1_modern_buttons(const W1ModernLayout *layout, const W1PanelModel *model, W1ModernButton *buttons)
{
    int k = layout->scale;
    ButtonRow row = {buttons, 0, layout->panel.left + 6 * k, layout->panel.right - 6 * k, 0, 0, k};
    row.x = row.left;
    row.y = layout->panel.top + 21 * k;
    for (int i = 0; i < 3; ++i) add_actions(&row, model->actions[i]);
    if (model->focus >= 0 && model->focus < row.count) buttons[model->focus].focused = 1;
    if (row.count && model->link_count) {
        row.x = row.left;
        row.y += 14 * k;
    }
    for (int i = 0; i < model->link_count; ++i) add_button(&row, model->links[i].label, strlen(model->links[i].label));
    return row.count;
}

void w1_modern_draw_panel(const W1Surface *to, const W1ModernLayout *layout, const W1PanelModel *model)
{
    W1ModernButton buttons[W1_MODERN_BUTTONS];
    int k = layout->scale, count = w1_modern_buttons(layout, model, buttons);
    int x = layout->panel.left + 6 * k, y = layout->panel.top + 3 * k;
    size_t cells = (size_t)((layout->panel.right - layout->panel.left) / (8 * k) - 1);
    w1_modern_fill(to, layout->panel, W1_FACE);
    w1_modern_bevel(to, layout->panel, k, 1);
    draw_text(to, x, y, k, model->status, cells, W1_LIGHT);
    draw_text(to, x, *model->status ? y + 9 * k : y, k, model->message, cells, W1_LIGHT);
    for (int i = 0; i < count; ++i) {
        const W1ModernButton *button = &buttons[i];
        uint32_t ink = button->focused ? W1_INK : W1_LIGHT;
        if (button->key) {
            w1_modern_fill(to, button->at, button->focused ? W1_LIGHT : 0x646464);
            w1_modern_bevel(to, button->at, k, button->focused);
        }
        draw_text(to, button->at.left + 4 * k, button->at.top + 2 * k, k, button->label, sizeof button->label, ink);
    }
}

static int heading_shown(int heading)
{
    return heading != MENU_SETTINGS || active_edition == W1_RETAIL_210;
}

static RECT heading_rect(const W1ModernLayout *layout, int heading)
{
    RECT at = layout->menu;
    at.left += 2 * layout->scale;
    for (int i = 0; i < HEADING_COUNT; ++i) {
        at.right = at.left + ((int)strlen(headings[i]) + 2) * 8 * layout->scale;
        if (i == heading) break;
        if (heading_shown(i)) at.left = at.right;
    }
    return at;
}

static int open_heading(void)
{
    return w1_display_menu_open ? HEADING_DISPLAY : menu_background.height ? menu_heading : -1;
}

static int row_count(int heading)
{
    return heading == HEADING_DISPLAY ? W1_UI_MODE_COUNT : board_menus[heading].count;
}

/* The same words as draw_board_menu, without the leading space of the original's fields. */
static void row_text(int heading, int row, const char **label, const char **shortcut)
{
    if (heading == HEADING_DISPLAY) {
        *label = mode_names[row];
        *shortcut = (int)w1_ui_mode() == row ? "shown" : row == ((int)w1_ui_mode() + 1) % W1_UI_MODE_COUNT ? "F11" : "";
        return;
    }
    *label = board_menus[heading].rows[row].label;
    if (heading == MENU_GAME && row == 0 && !march_state.observe_all) *label = " Observe On ";
    if (heading == MENU_GAME && row == 1 && !sound_enabled) *label = " Sound On ";
    while (**label == ' ') ++*label;
    *shortcut = board_menus[heading].rows[row].shortcut;
}

/* The open menu's box, or one of its rows. */
static RECT menu_rect(const W1ModernLayout *layout, int heading, int row)
{
    int k = layout->scale, cells = 0, y;
    RECT at = heading_rect(layout, heading);
    for (int i = 0; i < row_count(heading); ++i) {
        const char *label, *shortcut;
        row_text(heading, i, &label, &shortcut);
        int width = (int)(strlen(label) + strlen(shortcut));
        if (width > cells) cells = width;
    }
    at.right = at.left + (cells + 4) * 8 * k;
    at.top = at.bottom;
    y = at.top + 2 * k;
    for (int i = 0; i < row_count(heading); ++i) {
        if (heading != HEADING_DISPLAY && board_menus[heading].rows[i].separator_before) y += 4 * k;
        if (i == row) {
            SetRect(&at, at.left + k, y, at.right - k, y + 12 * k);
            return at;
        }
        y += 12 * k;
    }
    at.bottom = y + 2 * k;
    return at;
}

int w1_modern_heading_at(const W1ModernLayout *layout, int x, int y)
{
    POINT point = {x, y};
    for (int i = 0; i < HEADING_COUNT; ++i) {
        RECT at = heading_rect(layout, i);
        if (heading_shown(i) && PtInRect(&at, point)) return i;
    }
    return -1;
}

int w1_modern_row_at(const W1ModernLayout *layout, int x, int y)
{
    POINT point = {x, y};
    int heading = open_heading();
    for (int i = 0; heading >= 0 && i < row_count(heading); ++i) {
        RECT at = menu_rect(layout, heading, i);
        if (PtInRect(&at, point)) return i;
    }
    return -1;
}

static void draw_open_menu(const W1Surface *to, const W1ModernLayout *layout, int heading)
{
    int k = layout->scale, selected = heading == HEADING_DISPLAY ? w1_display_menu_row : menu_row;
    RECT box = menu_rect(layout, heading, -1);
    w1_modern_fill(to, box, W1_LIGHT);
    for (int i = 0; i < row_count(heading); ++i) {
        const char *label, *shortcut;
        RECT at = menu_rect(layout, heading, i);
        uint32_t ink = i == selected ? W1_LIGHT : W1_INK;
        row_text(heading, i, &label, &shortcut);
        if (i == selected) w1_modern_fill(to, at, W1_INK);
        if (heading != HEADING_DISPLAY && board_menus[heading].rows[i].separator_before) {
            RECT line = {box.left, at.top - 2 * k - 1, box.right, at.top - k - 1};
            w1_modern_fill(to, line, W1_FACE);
        }
        draw_text(to, at.left + 7 * k, at.top + 2 * k, k, label, strlen(label), ink);
        draw_text(to, at.right - ((int)strlen(shortcut) * 8 + 4) * k, at.top + 2 * k, k, shortcut, strlen(shortcut), ink);
    }
    w1_modern_bevel(to, box, k, 0);
}

void w1_modern_draw_menus(const W1Surface *to, const W1ModernLayout *layout)
{
    int k = layout->scale, open = open_heading();
    w1_modern_fill(to, layout->menu, W1_FACE);
    for (int i = 0; i < HEADING_COUNT; ++i) {
        RECT at = heading_rect(layout, i);
        if (!heading_shown(i)) continue;
        if (i == open) w1_modern_fill(to, at, W1_LIGHT);
        draw_text(to, at.left + 8 * k, at.top + (at.bottom - at.top - 8 * k) / 2, k, headings[i], 8,
                  i == open ? W1_INK : W1_LIGHT);
    }
    if (open >= 0) draw_open_menu(to, layout, open);
}
