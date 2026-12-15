#ifndef WARLORDS1_BOARD_PANEL_H
#define WARLORDS1_BOARD_PANEL_H
#include "picture.h"

/* What the turn panel says, apart from how it is drawn. The 640x200 panel and the Windows
 * Modern UI both read this, so the rules for its text and controls exist once. */
enum W1PanelKind {
    W1_PANEL_HIDDEN, W1_PANEL_ABOUT, W1_PANEL_QUIT, W1_PANEL_NOTICE, W1_PANEL_VECTOR_ARRIVAL,
    W1_PANEL_REPORT, W1_PANEL_TEXT
};

/* The dialog that fills the map window while the panel shows its text. */
enum W1PanelDialog {
    W1_DIALOG_NONE, W1_DIALOG_VECTOR_REVIEW, W1_DIALOG_FACTIONS, W1_DIALOG_HEROES, W1_DIALOG_STACK,
    W1_DIALOG_LIBRARY, W1_DIALOG_SEARCH_ITEMS, W1_DIALOG_HERO_ITEMS, W1_DIALOG_CITY
};

/* A shortcut beside the status or message line. It is left out of the 640x200 panel when the
 * line's own text needs the room (fits is 0). */
typedef struct {
    const char *label;
    uint8_t column, y, cells, fits;
} W1PanelLink;

enum { W1_PANEL_LINKS = 10 };

typedef struct {
    enum W1PanelKind kind;
    enum W1PanelDialog dialog;
    char status[79], message[128];
    const char *actions[3];
    W1PanelLink links[W1_PANEL_LINKS];
    int link_count;
    int focus;          /* the highlighted control of a city review, or -1 */
    W1Rectangle client; /* the framed dialog's client area, or zero width */
} W1PanelModel;

/* Reads the board state only; draws nothing. */
void w1_build_panel_model(W1PanelModel *model);
/* The notice or the text lines of a model, as the 640x200 panel shows them. */
void w1_draw_panel_model(W1Picture *frame, const W1PanelModel *model);

#endif
