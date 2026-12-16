#include <stdint.h>
#include "block_edition.h"

#include "block_words.h"
#include "hooks_r5g1.h"
#include "hooks_r6g1.h"

/* Board pull-down menu (segment 1583), round six. `menu` is the block from DGROUP 9e78, as in seg_1583.c:
   [9e78] is the navigation state address (it doubles as the picture that holds the saved background), [9e7a]
   the descriptor (heading table at +0, count at +4). Heading records are 0x26 bytes. */

#define MENU_BASE 0x9e78u
#define MENU(address) w1b_word(menu, MENU_BASE, (uint16_t)(address))
#define MENU_PUT(address, value) w1b_put(menu, MENU_BASE, (uint16_t)(address), (uint16_t)(value))

/* 1583:0a54. Put back what the pull-down of heading record `heading` covered: copy the saved background (the
   picture at [9e78]) over the screen (880eh) at the record's position (+0e, +10), size (+1e, +20), then release
   that picture's planes (3845:094e, original). With `restore_strip` nonzero and the strip flag at 1a94 set,
   clear the flag and copy the saved menu-bar strip (picture 1a96h, [8916]+4 wide, 10 high) back to the top
   left. The copies go through the blit pointer at ds:a6b0. `display` is the picture descriptor [8916] points at. */
void w1_restore_board_pull_down_background(int16_t heading, int16_t restore_strip, uint8_t *menu, uint8_t *strip_flag,
                                           const uint8_t *display_ref, const uint8_t *display)
{
    uint16_t record = (uint16_t)((uint16_t)heading * 0x26u + MENU(MENU(0x9e7au)));

    W1C_CALL(w1c_pin_blit8_g1)((uint16_t)MENU(0x9e78u), 0, 0, (int16_t)MENU(record + 0x1eu),
                               (int16_t)MENU(record + 0x20u), W1C_SCREEN, (int16_t)MENU(record + 0x0eu),
                               (int16_t)MENU(record + 0x10u));
    W1C_CALL(w1c_release_picture_planes_g1)(menu + ((int32_t)MENU(0x9e78u) - 0x9e78));
    if (restore_strip != 0 && w1b_word(strip_flag, 0x1a94u, 0x1a94u) != 0) {
        w1b_put(strip_flag, 0x1a94u, 0x1a94u, 0);
        W1C_CALL(w1c_pin_blit8_g1)(W1C_ADDR(0x1a96, 0x128e), 0, 0,
                                   (int16_t)w1b_word(display, W1C_SCREEN, (uint16_t)(w1b_word(display_ref, 0x8916u, 0x8916u) + 4u)),
                                   10, W1C_SCREEN, 0, 0);
    }
}

void w1_bind_board_menu_state(uint8_t *menu, uint8_t *descriptor);
void w1_allow_picture_video_memory(uint8_t *picture, const uint8_t *video_enabled);
void w1_sync_board_menu_heading_availability(uint16_t descriptor, uint8_t *menu, const uint8_t *view);

/* 1583:10cc. Set up the pull-down menu of the descriptor at `descriptor`: bind its state (1583:0006), allow the
   saved-background picture 1a96h video memory (3845:09f2), allocate its planes at the display width ([8916]+4)
   by 10 rows (3845:029e, original; a failure prints message 1abeh, 39e5:09fa, original, and carries on), clear
   the state's current and shown headings (+20, +22) to 0xff, flag every heading record (+16) as drawn and
   bring the headings' availability up to date (1583:101e). `picture` is the block at 1a96, `video` the word
   at 8712, `view` the words at 1aba, `display` the descriptor [8916] points at (at 880e). */
#undef MENU_BASE
#define MENU_BASE W1C_ADDR(0x9e78u, 0x9334u)
void w1_initialize_board_menu(uint8_t *menu, uint16_t descriptor, uint8_t *picture, const uint8_t *video,
                              const uint8_t *view, const uint8_t *display_ref, const uint8_t *display)
{
    w1_bind_board_menu_state(menu, menu + ((int32_t)descriptor - MENU_BASE));
    w1_allow_picture_video_memory(picture, video);
    if (W1C_CALL(w1c_allocate_planar_picture_g1)(
            picture, (int16_t)w1b_word(display, W1C_SCREEN, (uint16_t)(w1b_word(display_ref, 0x8916u, 0x8916u) + 4u)),
            10) == 0) {
        W1C_CALL(w1c_print_error_g1)(W1C_ADDR(0x1abeu, 0x12b6u));
    }
    MENU_PUT(MENU(MENU_BASE) + 0x22u, 0xffu);
    MENU_PUT(MENU(MENU_BASE) + 0x20u, 0xffu);
    for (uint16_t count = MENU(descriptor + 4u); count != 0; --count) {
        MENU_PUT(MENU(descriptor) + (uint16_t)(count - 1u) * 0x26u + 0x16u, 1);
    }
    w1_sync_board_menu_heading_availability(descriptor, menu, view);
}
