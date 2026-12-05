#include <stdint.h>

#include "block_io.h"
#include "block_words.h"
#include "hooks_r5_g2.h"
#include "hooks_r5g1.h"
#include "hooks_r6_g2.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g4.h"

/* Functions the checker reaches through its input script, near-call entries and mid-run file presence
   (tools/check_input.py, tools/check_calls.py near, tools/check_files.py flip). */

/* 12df:000a. A near fragment of the packed-picture reader 12df:0039: called whenever the read pointer SI has moved.
   While SI is below the window's upper half (the far pointer at the caller's BP+10h, signed compare) nothing happens.
   Else the upper half (count bytes, the caller's BP+14h) moves down to the window's start (the far pointer at BP+0Ch),
   DOS reads the next count bytes from the file (handle at BP+0Ah) into the upper half, and SI moves down by the
   half's distance. Returns the new SI. `window` and `upper` are the two far pointers' bytes, `window_off` and
   `upper_off` their offsets. */
uint16_t w1_refill_packed_picture_window(uint16_t si, uint16_t handle, uint8_t *window, uint16_t window_off,
                                         uint8_t *upper, uint16_t upper_off, uint16_t count)
{
    W1DosRegs regs = {0};
    uint16_t i;

    if ((int16_t)si < (int16_t)upper_off) {
        return si;
    }
    for (i = 0; i < count; ++i) { /* rep movsb: forward, byte by byte */
        window[i] = upper[i];
    }
    regs.ax = 0x3f00u;
    regs.bx = handle;
    regs.cx = count;
    regs.data = upper;
    w1_interrupt(0x21u, &regs);
    return (uint16_t)(si - upper_off + window_off);
}

/* Original callees of 11a6:01e2 with no hook elsewhere: 3845:09f2 forget a picture's planes, 3845:029e allocate
   a planar picture (its descriptor address, width, height; 0 when there is no room), 26d5:0008 the faction setup
   menu (1 to start a game, 0 to continue a saved one), 11a6:0388 load the combat pictures, 109f:0f9c load the
   world map (0 when it fails). */
W1C_CALLEE_HOOK(void, w1c_clear_picture_word_in, (uint16_t picture))
W1C_CALLEE_HOOK(uint16_t, w1c_allocate_picture_word_in, (uint16_t picture, uint16_t width, uint16_t height))
W1C_CALLEE_HOOK(uint16_t, w1c_open_faction_setup_menu_in, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_load_combat_pictures_in, (void))
W1C_CALLEE_HOOK(uint16_t, w1c_load_world_map_in, (void))

static void resource_error(uint16_t message)
{
    W1C_CALL(w1c_setup_message_g2)(0, 0, message, 0x0fu, 0);
    W1C_CALL(w1c_play_feedback_tone_g1)();
    W1C_CALL(w1c_wait_for_setup_key_g2)();
    W1C_CALL(w1c_exit_game_to_dos_g2)();
}

/* 11a6:01e2. Prepare the board pictures and load the world: picture 050a (360 x 160) is cleared and allocated
   (failing: "can't allocate off screen bitmap" at ds:061e, a tone, a key and the exit), the faction setup menu runs
   (its result is returned), disk 2 is asked for, the pointer hidden and the path (ds:aa64) becomes the save directory
   (ds:b2e8) and "picts\" (ds:063f). STRAT.PCK (EGA: ESTRAT.PCK) loads into 02ee, is copied to 032a and freed;
   ARMIES.PCK (EGA: EARMIES.PCK) loads into 03fc and builds the mask 02ec (data 041a, key 13 on EGA, else 0). The
   combat pictures load unless ds:2472 says they are loaded, 032a (224 x 160) is blitted to the screen at 198h,5, the
   world map loads (failing: "Couldn't load Illuria map" at ds:0672 and the exit) and the pointer comes back.
   `vga` is ds:8716, `combat` ds:2472. */
uint16_t w1_load_world_resources(uint8_t *path, const uint8_t *directory, const uint8_t *folder, const uint8_t *vga,
                                 const uint8_t *combat)
{
    uint16_t result, n = 0, i;
    int ega = w1b_word(vga, 0x8716u, 0x8716u) == 0;

    W1C_CALL(w1c_clear_picture_word_in)(0x050au);
    if (W1C_CALL(w1c_allocate_picture_word_in)(0x050au, 0x168u, 0xa0u) == 0) {
        resource_error(0x061eu);
    }
    result = W1C_CALL(w1c_open_faction_setup_menu_in)();
    W1C_CALL(w1c_wait_for_resource_disk_g1)(2);
    W1C_CALL(w1c_hide_pointer_g2)();
    do {
        path[n] = directory[n];
    } while (directory[n++] != 0);
    --n;
    i = 0;
    do {
        path[n + i] = folder[i];
    } while (folder[i++] != 0);
    if (W1C_CALL(w1c_load_packed_picture_env)(0x02eeu, path, ega ? 0x0650u : 0x0646u) != 0) {
        W1C_CALL(w1c_duplicate_planar_word_g4)(0x02eeu, 0x032au);
        W1C_CALL(w1c_release_planes_word_g4)(0x02eeu);
    }
    if (W1C_CALL(w1c_load_packed_picture_env)(0x03fcu, path, ega ? 0x0666u : 0x065bu) != 0) {
        W1C_CALL(w1c_build_planar_picture_mask_g4)(0x02ecu, 0x03fcu, 0x041au, ega ? 0x0du : 0);
    }
    if (w1b_word(combat, 0x2472u, 0x2472u) == 0) {
        W1C_CALL(w1c_load_combat_pictures_in)();
    }
    W1C_CALL(w1c_pin_blit8_g1)(0x032au, 0, 0, 0xe0, 0xa0, 0x880eu, 0x198, 5);
    if (W1C_CALL(w1c_load_world_map_in)() == 0) {
        resource_error(0x0672u);
    }
    W1C_CALL(w1c_restore_pointer_g2)();
    return result;
}
