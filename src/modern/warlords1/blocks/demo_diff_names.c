#include <stdint.h>
#include <string.h>

#include "block_words.h"
#include "hero_recruitment.h"
#include "hooks_group2.h"
#include "hooks_r10a.h"
#include "hooks_r10d.h"
#include "hooks_r7_g4.h"

W1C_CALLEE_HOOK(void, w1c_demo_name_fill, (uint16_t rectangle, int16_t ink, int16_t background))

/* 1000:86a6. Demo names are chosen inside the dialog. The table contains
   62 names and no suffix or used-name array. Use the live Demo roll. */
void w1_demo_hero_name_dialog(const uint8_t *names, const uint8_t *vga, const uint8_t *style,
                              const uint8_t *size, const uint8_t *fonts, uint8_t *window,
                              uint8_t *rng, uint8_t *out)
{
    static W1HeroRules rules;
    uint32_t state;
    uint64_t box = 0;
    int color = w1b_word(vga, 0, 0) != 0;
    int16_t frame;
    uint16_t rectangle;

    W1C_CALL(w1c_hide_pointer_r10a)();
    frame = W1C_CALL(w1c_hatred_level_r10d)((int16_t)w1b_word(size, 0, 0), (int16_t)w1b_word(size, 0, 2));
    w1b_put(window, 0, 0, (uint16_t)W1C_CALL(w1c_open_window_r10d)(0, frame, 0x2632,
                                                                  (int16_t)w1b_word(style, 0, 0), 0));
    W1C_CALL(w1c_prepare_report_r10d)();
    W1C_CALL(w1c_button_state_r10a)(30, 1);
    W1C_CALL(w1c_button_state_r10a)(31, 0);
    rectangle = W1C_CALL(w1c_set_rectangle_bounds_g2)(&box, 26, 17, 124, 11);
    W1C_CALL(w1c_demo_name_fill)(rectangle, color ? 5 : 8, color ? 2 : 15);
    W1C_CALL(w1c_set_font_r10a)(w1b_word(fonts, 0, 14));
    W1C_CALL(w1c_draw_text_r10a)(31, 5, 0x2633);

    for (uint16_t i = 0; i < 62; ++i) {
        uint16_t at = w1b_word(names, 0x1dd0, (uint16_t)(0x20ca + 2 * i));
        const char *name = (const char *)names + (at - 0x1dd0);
        strncpy(rules.names[i], name, sizeof rules.names[i] - 1);
    }
    memcpy(&state, rng, sizeof state);
    w1_suggest_hero_name(W1_DEMO_102, NULL, &rules, (char *)out, &state);
    memcpy(rng, &state, sizeof state);
    (void)W1C_CALL(w1c_edit_board_text_g4)(0x9b72, 29, 19, 15, 120,
                                          w1b_word(fonts, 0, 2), w1b_word(fonts, 0, 0));
    W1C_CALL(w1c_button_state_r10a)(31, 1);
    W1C_CALL(w1c_restore_pointer_r10a)();
}
