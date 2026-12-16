#include <stdint.h>
#include "block_edition.h"

#include "hooks_r10a.h"

/* Turn hand-over and city reports (segments 2f0e, 3587), round 10 batch a. Block form from the disassembly. */

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

static void set_word(uint8_t *at, uint16_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
}

/* 2f0e:091a finish_human_setup. 277d:0286(0), the report city index ds:737c reset, then the city reports
   (2f0e:095c): one shown returns 1; none prepares the review (16c7:0150(1, 1)), redraws the command panel and
   returns 0. */
int16_t w1_finish_human_setup_r10a(uint8_t *index)
{
    W1C_CALL(w1c_setup_step_r10a)(0);
    set_word(index, 0);
    if (W1C_CALL(w1c_city_reports_r10a)() != 0) {
        return 1;
    }
    W1C_CALL(w1c_prepare_review_r10a)(1, 1);
    W1C_CALL(w1c_redraw_panel_r10a)();
    return 0;
}

/* 2f0e:095c process_human_city_reports. At index 4fh (ds:737c) the index resets and 0 is returned.
   Otherwise from the index on, while below 80 (signed), the city record pointer ds:737e = 4632h + 100 *
   index is set and 2f0e:0ad8(index, text) builds a report into a 100-byte local; a nonzero result is shown
   (2f0e:0f0c(text, index)) and ends the walk after the index steps on. Returns the last result. `index`
   holds ds:737c and ds:737e. */
int16_t w1_process_human_city_reports_r10a(uint8_t *index)
{
    uint8_t text[100];
    int16_t result = 0;

    if (word_at(index) == 0x4f) {
        set_word(index, 0);
        return 0;
    }
    while (result == 0 && (int16_t)word_at(index) < 0x50) {
        set_word(index + 2, (uint16_t)(word_at(index) * 0x64 + W1C_ADDR(0x4632, 0x3a90)));
        result = W1C_CALL(w1c_build_city_report_r10a)((int16_t)word_at(index), text);
        if (result != 0) {
            W1C_CALL(w1c_show_city_report_r10a)(text, (int16_t)word_at(index));
        }
        set_word(index, (uint16_t)(word_at(index) + 1));
    }
    return result;
}

/* 3587:020e draw_label_field. Draws the characters of `text` from x while the running sum of their widths
   (3587:0280, signed characters) stays below `width`, each glyph by 3587:00a2 returning the next x. When the
   field is not full it is padded (3587:0362(x, y, width - used)) and that result returned, else the x. */
int16_t w1_draw_label_field_r10a(int16_t x, int16_t y, const uint8_t *text, int16_t width)
{
    int16_t used = 0;

    while (*text != 0) {
        used = (int16_t)(used + W1C_CALL(w1c_glyph_width_r10a)((int8_t)*text));
        if (used >= width) {
            break;
        }
        x = W1C_CALL(w1c_draw_glyph_r10a)(x, y, (int8_t)*text);
        ++text;
    }
    if (used >= width) {
        return x;
    }
    return W1C_CALL(w1c_pad_field_r10a)(x, y, (int16_t)(width - used));
}
