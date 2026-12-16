#include <stdint.h>
#include "block_edition.h"

#include "dialog_r6.h"

/* 1888:00e8. The board text dialog: title 2aaah, size 2b34h by 2b36h, buttons 8, 9 and 10; the heading at 2aabh
   (8, 6), five text lines at x 50 (2ab7h to 2af6h at y 24 to 64), the frame (ink 0: horizontal spans at y 20 and
   76 from x 45, 180 long; vertical spans at x 45 and 225 from y 20, 56 long), then lines at (8, 80) and (8, 90). */
void w1_open_sage_advice_dialog(OPENER_ARGS)
{
    const uint16_t base = W1C_ADDR(0x2aaau, 0x2148u);

    begin_dialog(panel, base, W1C_ADDR(0x2b34u, 0x21d2u), W1C_ADDR(0x2b36u, 0x21d4u), style, bounds, handle, board);
    enable(8);
    enable(9);
    enable(10);
    select_font(font);
    line(panel, base, 8, 6, W1C_ADDR(0x2aab, 0x2149));
    line(panel, base, 0x32, 0x18, W1C_ADDR(0x2ab7, 0x2155));
    line(panel, base, 0x32, 0x22, W1C_ADDR(0x2ac6, 0x2164));
    line(panel, base, 0x32, 0x2c, W1C_ADDR(0x2ad8, 0x2176));
    line(panel, base, 0x32, 0x36, W1C_ADDR(0x2ae8, 0x2186));
    line(panel, base, 0x32, 0x40, W1C_ADDR(0x2af6, 0x2194));
    (void)W1C_CALL(w1c_set_active_drawing_ink_g2)(0);
    W1C_CALL(w1c_context_hspan_g2)(0x2d, 0x14, 0xb4);
    W1C_CALL(w1c_context_hspan_g2)(0x2d, 0x4c, 0xb4);
    W1C_CALL(w1c_context_vspan_g2)(0x2d, 0x14, 0x38);
    W1C_CALL(w1c_context_vspan_g2)(0xe1, 0x14, 0x38);
    line(panel, base, 8, 0x50, W1C_ADDR(0x2b04, 0x21a2));
    line(panel, base, 8, 0x5a, W1C_ADDR(0x2b1a, 0x21b8));
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1888:025a. The altar prayer question: title 2b38h, size 2b72h by 2b74h, buttons 13 and 14, lines at (8, 10)
   and (8, 30) (2b39h, 2b55h). */
void w1_open_altar_confirmation(OPENER_ARGS)
{
    const uint16_t base = W1C_ADDR(0x2b38u, 0x21d6u);

    begin_dialog(panel, base, W1C_ADDR(0x2b72u, 0x2210u), W1C_ADDR(0x2b74u, 0x2212u), style, bounds, handle, board);
    enable(0xd);
    enable(0xe);
    select_font(font);
    line(panel, base, 8, 10, W1C_ADDR(0x2b39, 0x21d7));
    line(panel, base, 8, 0x1e, W1C_ADDR(0x2b55, 0x21f3));
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1888:02e8. The throne question: title 2b76h, size 2bb8h by 2bbah, buttons 15 and 16, lines at (8, 6), (8, 16)
   and (8, 30) (2b77h, 2b8dh, 2b9bh). */
void w1_open_throne_confirmation(OPENER_ARGS)
{
    const uint16_t base = W1C_ADDR(0x2b76u, 0x2214u);

    begin_dialog(panel, base, W1C_ADDR(0x2bb8u, 0x2256u), W1C_ADDR(0x2bbau, 0x2258u), style, bounds, handle, board);
    enable(0xf);
    enable(0x10);
    select_font(font);
    line(panel, base, 8, 6, W1C_ADDR(0x2b77, 0x2215));
    line(panel, base, 8, 0x10, W1C_ADDR(0x2b8d, 0x222b));
    line(panel, base, 8, 0x1e, W1C_ADDR(0x2b9b, 0x2239));
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1888:038a. The Exit to DOS question: title 2bbch, size 2bcah by 2bcch, buttons 17 and 18, the prompt at
   (64, 20) (2bbdh). */
void w1_open_quit_confirmation(OPENER_ARGS)
{
    const uint16_t base = W1C_ADDR(0x2bbcu, 0x225au);

    begin_dialog(panel, base, W1C_ADDR(0x2bcau, 0x2268u), W1C_ADDR(0x2bccu, 0x226au), style, bounds, handle, board);
    enable(0x11);
    enable(0x12);
    select_font(font);
    line(panel, base, 0x40, 0x14, W1C_ADDR(0x2bbd, 0x225b));
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1888:0404. The city raze question: title 2bceh, size 2be6h by 2be8h, buttons 44 and 45, the prompt at
   (38, 20) (2bcfh). */
void w1_open_raze_confirmation(OPENER_ARGS)
{
    const uint16_t base = W1C_ADDR(0x2bceu, 0x226cu);

    begin_dialog(panel, base, W1C_ADDR(0x2be6u, 0x2284u), W1C_ADDR(0x2be8u, 0x2286u), style, bounds, handle, board);
    enable(0x2c);
    enable(0x2d);
    select_font(font);
    line(panel, base, 0x26, 0x14, W1C_ADDR(0x2bcf, 0x226d));
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1888:05ce. The disband question: title 2c2ah, size 2c54h by 2c56h, buttons 48 and 49; a single army (the
   word at ds:377c zero) shows 2c41h at (56, 20), a group 2c2bh at (40, 20). */
void w1_open_disband_confirmation(OPENER_ARGS, const uint8_t *group)
{
    const uint16_t base = W1C_ADDR(0x2c2au, 0x22c8u);

    begin_dialog(panel, base, W1C_ADDR(0x2c54u, 0x22f2u), W1C_ADDR(0x2c56u, 0x22f4u), style, bounds, handle, board);
    enable(0x30);
    enable(0x31);
    select_font(font);
    if (w1b_word(group, 0x377cu, 0x377cu) == 0) {
        line(panel, base, 0x38, 0x14, W1C_ADDR(0x2c41, 0x22df));
    } else {
        line(panel, base, 0x28, 0x14, W1C_ADDR(0x2c2b, 0x22c9));
    }
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1888:0c8c. The About dialog: title 2d74h, size 2e9ah by 2e9ch, button 52, then eleven lines: the heading
   (28, 2) and ten more from 2d8fh to 2e84h (the third at x 64, the rest at x 8). */
void w1_open_about_board_dialog(OPENER_ARGS)
{
    static const uint16_t texts[10][3] = {{8, 0x10, 0x2d8f}, {0x40, 0x1b, 0x2dae}, {8, 0x28, 0x2dbf},
                                          {8, 0x34, 0x2dd3}, {8, 0x40, 0x2def}, {8, 0x4c, 0x2e0c},
                                          {8, 0x5a, 0x2e27}, {8, 0x66, 0x2e45}, {8, 0x72, 0x2e66},
                                          {8, 0x7e, 0x2e84}};
    const uint16_t base = 0x2d74u;

    begin_dialog(panel, base, 0x2e9au, 0x2e9cu, style, bounds, handle, board);
    enable(0x34);
    select_font(font);
    line(panel, base, 0x1c, 2, 0x2d75);
    for (int index = 0; index < 10; ++index) {
        line(panel, base, (int16_t)texts[index][0], (int16_t)texts[index][1], texts[index][2]);
    }
    W1C_CALL(w1c_restore_pointer_g2)();
}

/* 1888:0dbe. The surrender offer: title 2e9eh, size 2f7ah by 2f7ch, buttons 55 and 56, seven lines from 2e9fh
   to 2f5ah (the first at x 64, y 6; the rest at x 8, y 20 to 80 in steps of 12). */
void w1_open_surrender_offer_dialog(OPENER_ARGS)
{
    static const uint16_t texts[6] = {W1C_ADDR(0x2eb0, 0x255e), W1C_ADDR(0x2ed4, 0x2582), W1C_ADDR(0x2ef6, 0x25a4), W1C_ADDR(0x2f15, 0x25c3), W1C_ADDR(0x2f38, 0x25e6), W1C_ADDR(0x2f5a, 0x2608)};
    const uint16_t base = W1C_ADDR(0x2e9eu, 0x254cu);

    begin_dialog(panel, base, W1C_ADDR(0x2f7au, 0x2628u), W1C_ADDR(0x2f7cu, 0x262au), style, bounds, handle, board);
    enable(0x37);
    enable(0x38);
    select_font(font);
    line(panel, base, 0x40, 6, W1C_ADDR(0x2e9f, 0x254d));
    for (int index = 0; index < 6; ++index) {
        line(panel, base, 8, (int16_t)(0x14 + 12 * index), texts[index]);
    }
    W1C_CALL(w1c_restore_pointer_g2)();
}
