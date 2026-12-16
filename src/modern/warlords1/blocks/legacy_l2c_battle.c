#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_io.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"
#include "hooks_r5g1.h"
#include "hooks_r6_g2.h"
#include "player_orders.h"

/* Block-form wrappers (legacy list 2, part 3, retail 2.10): the strategic-map focus move and the battle casualty
   flash, calling the original draw callees so their arguments and effects are compared. */

/* 1c65:01bf: wait the given number of timer ticks or until a key or click; 366c:0006: wait for a retrace. */
W1C_CALLEE_HOOK(void, w1c_wait_ticks_l2c, (uint16_t ticks))
W1C_CALLEE_HOOK(void, w1c_retrace_l2c, (void))

static uint16_t word_of(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static void put_word_of(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

/* One step of the focus marker (the 32 by 9 sprite saved in picture 340ch, shown on the map picture 880eh): the
   old position is restored, the new one saved and the marker drawn there, then two retraces. */
static void step_marker(void *context, W1FocusMarker from, W1FocusMarker to)
{
    uint8_t *marker = (uint8_t *)context;
    uint64_t rectangle = 0;

    W1C_CALL(w1c_pin_blit8_g1)(W1C_MARKER_BACKUP, 0, 0, 0x20, 9, W1C_SCREEN, (uint16_t)((uint16_t)(from.x * 2 + 0x19b) & 0xfff8u),
                               (int16_t)(from.y + 7));
    W1C_CALL(w1c_pin_blit8_g1)(W1C_SCREEN, (int16_t)((uint16_t)(to.x * 2 + 0x19b) & 0xfff8u), (int16_t)(to.y + 7), 0x20, 9,
                               W1C_MARKER_BACKUP, 0, 0);
    put_word_of(marker, (uint16_t)to.x);
    put_word_of(marker + 2, (uint16_t)to.y);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0x60, 0x80, 0x13, 9);
    W1C_CALL(w1c_draw_masked_sprite_g2)(W1C_ARMIES, &rectangle, (int16_t)(to.x * 2 + 0x19b), (int16_t)(to.y + 7), W1C_ARMY_MASK, 0x60,
                                       0x80);
    W1C_CALL(w1c_retrace_l2c)();
    W1C_CALL(w1c_retrace_l2c)();
}

/* 1b90:0aee. The marker (ds:ae26, ds:ae28) moves two pixels a step to the target and the focus (ds:af00, ds:af04)
   and the viewport words (top ad60, left b712, right b6f6, bottom d1ca) are set. */
uint16_t w1b_center_board_focus(int16_t x, int16_t y, uint8_t *marker, uint8_t *focus_x, uint8_t *focus_y, uint8_t *top,
                                uint8_t *left, uint8_t *right, uint8_t *bottom)
{
    W1Viewport view;
    W1FocusMarker point;

    memset(&view, 0, sizeof view);
    point.x = (int16_t)word_of(marker);
    point.y = (int16_t)word_of(marker + 2);
    W1C_CALL(w1c_hide_pointer_g2)();
    (void)w1_center_board_focus(&view, &point, x, y, step_marker, marker);
    put_word_of(focus_x, (uint16_t)view.x);
    put_word_of(focus_y, (uint16_t)view.y);
    put_word_of(top, (uint16_t)view.top);
    put_word_of(left, (uint16_t)view.left);
    put_word_of(right, (uint16_t)view.right);
    put_word_of(bottom, (uint16_t)view.bottom);
    W1C_CALL(w1c_restore_pointer_g2)();
    return 1;
}

/* 1ae7:0000. Flash the casualty sprite (the 32 by 14 cell at 40h, 7Eh of the sheet 3fch) over the tile at (x, y) of
   the battle picture, wait five ticks, then put the saved cell (picture 528h at 600, 0) back. */
uint16_t w1b_flash_battle_casualty(uint16_t x, uint16_t y)
{
    uint64_t rectangle = 0;

    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0x40, 0x7e, 0x20, 0xe);
    W1C_CALL(w1c_draw_masked_sprite_g2)(W1C_ARMIES, &rectangle, (int16_t)x, (int16_t)y, W1C_ARMY_MASK,
                                       (uint16_t)(rectangle & 0xffffu), (uint16_t)((rectangle >> 16) & 0xffffu));
    W1C_CALL(w1c_wait_ticks_l2c)(5);
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 600, 0, 0x20, 0xe);
    W1C_CALL(w1c_copy_picture_to_window_g2)(W1C_TERRAIN, &rectangle, (int16_t)x, (int16_t)y);
    return 1;
}
