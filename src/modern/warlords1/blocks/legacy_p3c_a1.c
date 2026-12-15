#include <stdint.h>
#include <string.h>

#include "block_io.h"
#include "block_words.h"
#include "hooks_r5_g2.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g5.h"
#include "picture.h"
#include "text_editor.h"

/* Block-form wrappers (retail 2.10) over the live picture decoder and board text editor. */

uint16_t w1_refill_packed_picture_window(uint16_t si, uint16_t handle, uint8_t *window, uint16_t window_off,
                                         uint8_t *upper, uint16_t upper_off, uint16_t count);

/* The original's file window: a far buffer whose upper half DOS refills (12df:000a) after every command. */
typedef struct {
    uint8_t *at, *window, *upper;
    uint16_t handle, half;
} PackedWindowP3c1;

static int window_read_p3c1(void *context, uint8_t *bytes, size_t count)
{
    PackedWindowP3c1 *source = context;
    memcpy(bytes, source->at, count);
    source->at += count;
    return 1;
}

static void window_refill_p3c1(void *context)
{
    PackedWindowP3c1 *source = context;
    uint16_t si = (uint16_t)(source->at - source->window);
    si = w1_refill_packed_picture_window(si, source->handle, source->window, 0, source->upper,
                                         (uint16_t)(source->upper - source->window), source->half);
    source->at = source->window + si;
}

/* 12df:0039 decode_picture_planes(plane0 far, handle, window far, upper far, half, size, planes, plane1 far,
   plane2 far, plane3 far, counter). DOS reads two halves into the window, then the live decoder fills the four
   planes, size bytes each, from it: a byte below 80h copies that many plus one literal bytes, else it and the next
   byte are a negative distance back in the plane and the third the run length less one. The window refills
   after every command. The callers pass 4 planes and counter 0. */
void w1b_decode_picture_planes(uint8_t *plane0, uint16_t handle, uint8_t *window, uint8_t *upper, uint16_t half,
                               uint16_t size, uint8_t *plane1, uint8_t *plane2, uint8_t *plane3)
{
    W1DosRegs regs = {0};
    PackedWindowP3c1 source;
    W1PackedSource reader = {window_read_p3c1, window_refill_p3c1, NULL};
    uint8_t *planes[4];

    regs.ax = 0x3f00u;
    regs.bx = handle;
    regs.cx = (uint16_t)(half << 1);
    regs.data = window;
    w1_interrupt(0x21u, &regs);
    source.at = window;
    source.window = window;
    source.upper = upper;
    source.handle = handle;
    source.half = half;
    reader.context = &source;
    planes[0] = plane0;
    planes[1] = plane1;
    planes[2] = plane2;
    planes[3] = plane3;
    (void)w1_decode_packed_planes(&reader, planes, size);
}

/* The editor's drawing and input: the original's callees, in the order it calls them. */
typedef struct {
    int16_t x, y, at;
    uint16_t font_a, font_b;
} EditorFieldP3c1;

static uint16_t editor_clock_p3c1(void *context)
{
    uint8_t ticks[4] = {0};
    (void)context;
    (void)W1C_CALL(w1c_bios_ticks_g5)(0, ticks);
    return w1b_word(ticks, 0, 0);
}

static void editor_cell_p3c1(void *context, unsigned index, int cursor, char cell)
{
    EditorFieldP3c1 *field = context;
    if (index == 0) field->at = field->x;
    W1C_CALL(w1c_set_font_g2)(cursor ? field->font_b : field->font_a);
    field->at = W1C_CALL(w1c_draw_glyph_g2)(field->at, field->y, (int16_t)(uint8_t)cell);
}

static int editor_key_p3c1(void *context)
{
    EditorFieldP3c1 *field = context;
    uint8_t event[16] = {0};
    W1C_CALL(w1c_set_font_g2)(field->font_a);
    W1C_CALL(w1c_dequeue_window_event_g5)(0xffffu, 0xffffu, event);
    return w1b_word(event, 0, 0) == 7 ? (int)w1b_word(event, 0, 2) : -1;
}

static void editor_alert_p3c1(void *context)
{
    (void)context;
    W1C_CALL(w1c_play_feedback_tone_g1)();
}

/* 16e8:0504 edit_board_text(text, x, y, width, field, font_a, font_b). The pointer is hidden, the text copied to
   the editor and the live loop runs it: font_a for the field, font_b for the cursor cell, one glyph per cell
   from x. Enter copies the width's characters back; then the text is drawn as a label (x, y, text, field), the
   pointer restored and the last key returned. text_off is the text's DGROUP offset. */
int16_t w1b_edit_board_text(uint8_t *text, uint16_t text_off, int16_t x, int16_t y, uint16_t width, int16_t field,
                            uint16_t font_a, uint16_t font_b)
{
    EditorFieldP3c1 cells = {x, y, x, font_a, font_b};
    W1TextEditorLoop loop = {editor_clock_p3c1, editor_cell_p3c1, editor_key_p3c1, editor_alert_p3c1, NULL};
    W1TextEditor editor;
    unsigned key;

    W1C_CALL(w1c_hide_pointer_g2)();
    memset(&editor, 0, sizeof editor);
    for (size_t i = 0; i + 1 < sizeof editor.text && text[i]; ++i)
        editor.text[i] = (char)text[i];
    W1C_CALL(w1c_set_font_g2)(font_a);
    loop.context = &cells;
    key = w1_run_board_text_editor(&editor, width, &loop);
    if (key == 13) memcpy(text, editor.text, width);
    (void)W1C_CALL(w1c_draw_label_field_g2)(x, y, text_off, field);
    W1C_CALL(w1c_restore_pointer_g2)();
    return (int16_t)key;
}
