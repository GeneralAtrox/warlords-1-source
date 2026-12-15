#include "text_editor.h"
#include <string.h>

int w1_edit_board_text(W1TextEditor *editor, unsigned width, unsigned key)
{
    unsigned at = editor->cursor;
    if (!width || width >= sizeof editor->text || at >= width) return 0;
    unsigned last = width - 1;
    editor->alert = 0;
    switch (key) {
    case 13:
        if (at && at < last) memset(editor->text + at, 0, width - at);
        return key;
    case 9: case 27: case 0x10f: case 0x148: case 0x150:
        return key;
    case 0x147:
        editor->cursor = 0;
        break;
    case 8: case 0x14b:
        if (at) --editor->cursor;
        else editor->alert = 1;
        break;
    case 0x153:
        memmove(editor->text + at, editor->text + at + 1, last - at);
        editor->text[last] = 0;
        break;
    case 0x14f:
        at = last;
        while (at && !editor->text[at]) --at;
        editor->cursor = (int16_t)(at && at < last ? at + 1 : at);
        break;
    default:
        if (key >= 32 && key <= 'z')
            editor->text[at] = (char)key;
        else if (key != 0x14d) break;
        if (at < last) ++editor->cursor;
        else if (editor->reached_end) editor->alert = 1;
        else editor->reached_end = 1;
        break;
    }
    return 0;
}

unsigned w1_run_board_text_editor(W1TextEditor *editor, unsigned width, const W1TextEditorLoop *loop)
{
    int redraw = 1, blink = 0, drawn = 0;
    /* The DOS code reads the clock, then compares later readings with an uninitialised word: the first
     * comparison is taken as more than four ticks apart. */
    uint16_t last = loop->clock(loop->context);
    int first = 1;
    for (;;) {
        uint16_t now = loop->clock(loop->context);
        int16_t moved = (int16_t)(now - last);
        int16_t distance = (int16_t)(moved < 0 ? -(int)moved : moved); /* 16-bit: 8000h stays negative */
        if (first || distance > 4) {
            last = now;
            blink ^= 1;
            first = 0;
        }
        if (drawn != blink || redraw) {
            for (unsigned i = 0; i < width; ++i) {
                int cursor = (int)i == editor->cursor && !blink;
                char cell = editor->text[i];
                if (cursor && (!cell || cell == ' ')) cell = '`';
                else if (!cell) cell = ' ';
                loop->draw_cell(loop->context, i, cursor, cell);
            }
            drawn = blink;
            redraw = 0;
        }
        int key = loop->next_key(loop->context);
        if (key < 0) continue;
        unsigned done = (unsigned)w1_edit_board_text(editor, width, (unsigned)key);
        if (done) return done;
        redraw = 1;
        if (key == 0x147 || key == 8 || key == 0x14b || key == 0x14f || (key >= 32 && key <= 'z'))
            blink = 0;
        if (editor->alert) loop->alert(loop->context);
    }
}
