#ifndef WARLORDS1_TEXT_EDITOR_H
#define WARLORDS1_TEXT_EDITOR_H
#include <stdint.h>

typedef struct {
    char text[20];
    int16_t cursor, reached_end, alert;
} W1TextEditor;

/* Returns the original terminating key, or zero while editing. */
int w1_edit_board_text(W1TextEditor *editor, unsigned width, unsigned key);

#endif
