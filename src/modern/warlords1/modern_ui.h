#ifndef WARLORDS1_MODERN_UI_H
#define WARLORDS1_MODERN_UI_H
#include "board_win32.h"
#include "board_panel.h"

/* The Modern UI draws the game into a 32-bit picture of the window's own size. It reads the
 * board's 640x200 frame and state and never changes either: game.view stays nine by eight. */
enum { W1_MODERN_BUTTONS = 24 };
/* The Display heading follows the game's seven; it belongs to the window, not the board. */
enum { W1_DISPLAY_HEADING = 7 };
/* 0xRRGGBB, the light, face and shadow greys of the original's bevels. */
enum { W1_LIGHT = 0xF4F4F4, W1_FACE = 0x747474, W1_SHADE = 0x404040, W1_INK = 0x000000 };

typedef struct {
    uint32_t *pixels;
    int width, height;
} W1Surface;

/* The map tiles on show. It always holds the whole of game.view. */
typedef struct {
    int left, top, cols, rows;
} W1ModernCamera;

/* Window rectangles. base_w by base_h is the largest 4:3 picture that fits: 640x200 DOS pixels
 * map to it, so one DOS pixel is base_w/640 wide and base_h/200 high. */
typedef struct {
    int base_w, base_h, scale;
    RECT area, menu, map, side, panel;
    RECT canvas; /* where the camera's tiles land; partial tiles reach outside map */
    W1ModernCamera camera;
} W1ModernLayout;

/* What the board's frame shows besides the plain map. */
typedef struct {
    int overlay;       /* a dialog or picture covers the map: pane_from is its part of the frame */
    int native_panel;  /* the panel holds the model's text and nothing else */
    int marker;        /* the strategic map shows the focus marker */
    W1Rectangle pane_from;
    W1Rectangle picker; /* the open save window, or zero width */
    W1PanelModel model;
    const uint8_t *frame, *clean; /* 640x200 colour indices; clean is without menu and save window */
} W1ModernScene;

typedef struct {
    RECT at;
    char label[40];
    unsigned key; /* for w1_board_answer, or 0x112 to end the turn */
    int focused;
} W1ModernButton;

/* board_win32_view.c */
uint32_t w1_ui_color(const W1GameBoard *board, unsigned index);
void w1_ui_blit(const W1Surface *to, const RECT *at, const RECT *clip, const uint8_t *pixels, int stride,
                const W1Rectangle *from, const uint32_t palette[16], int point);
void w1_modern_layout(W1ModernLayout *layout, int width, int height, enum W1UiMode mode);
RECT w1_modern_pane(const W1ModernLayout *layout, const W1ModernScene *scene);
RECT w1_modern_picker_pane(const W1ModernLayout *layout, const W1Rectangle *client);
RECT w1_modern_frame_panel(const W1ModernLayout *layout);
/* modern_ui_map.c */
int w1_modern_available(const W1GameBoard *board);
W1ModernCamera w1_modern_camera(int cols, int rows);
void w1_modern_scene(const W1GameBoard *board, W1ModernScene *scene);
int w1_modern_draw_map(const W1Surface *to, const W1ModernLayout *layout, const uint32_t palette[16]);
void w1_modern_draw_marker(const W1Surface *to, const W1ModernLayout *layout);
/* modern_ui_chrome.c */
extern int w1_display_menu_open, w1_display_menu_row;
void w1_modern_fill(const W1Surface *to, RECT at, uint32_t color);
void w1_modern_bevel(const W1Surface *to, RECT at, int thickness, int sunken);
void w1_modern_dim(const W1Surface *to, RECT at);
int w1_modern_buttons(const W1ModernLayout *layout, const W1PanelModel *model, W1ModernButton *buttons);
void w1_modern_draw_panel(const W1Surface *to, const W1ModernLayout *layout, const W1PanelModel *model);
void w1_modern_draw_menus(const W1Surface *to, const W1ModernLayout *layout);
int w1_modern_heading_at(const W1ModernLayout *layout, int x, int y);
int w1_modern_row_at(const W1ModernLayout *layout, int x, int y);
/* modern_ui_input.c: the pointer, without a window. Returns 1 when the picture must be redrawn. */
int w1_modern_pointer(W1GameBoard *board, int width, int height, int x, int y,
                      enum W1MenuPointerEvent event, unsigned buttons, int inspect);

#endif
