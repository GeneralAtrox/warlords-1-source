#ifndef WARLORDS1_TEXT_EDITOR_H
#define WARLORDS1_TEXT_EDITOR_H
#include <stdint.h>

typedef struct {
    char text[20];
    int16_t cursor, reached_end, alert;
} W1TextEditor;

/* Returns the original terminating key, or zero while editing. */
int w1_edit_board_text(W1TextEditor *editor, unsigned width, unsigned key);

/* The DOS editor's own loop (16e8:0504) around w1_edit_board_text: the cursor cell blinks when the clock's
 * low word has moved more than four ticks, the field is drawn cell by cell when the blink or the text changed,
 * then one event is taken; next_key gives its key, or -1 for an event that is not a key. */
typedef struct {
    uint16_t (*clock)(void *context);
    void (*draw_cell)(void *context, unsigned index, int cursor, char cell);
    int (*next_key)(void *context);
    void (*alert)(void *context);
    void *context;
} W1TextEditorLoop;

unsigned w1_run_board_text_editor(W1TextEditor *editor, unsigned width, const W1TextEditorLoop *loop);

#endif
