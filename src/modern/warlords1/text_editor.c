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
        editor->cursor = at && at < last ? at + 1 : at;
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
