#include <stdint.h>

#include "block_io.h"
#include "hooks_r5_g2.h"
#include "hooks_r5g1.h"
#include "hooks_r6_g2.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g4.h"
#include "hooks_r8d.h"
#include "hooks_r9h.h"

/* World resources (segment 11a6), round 9 batch h. */

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

/* The original's inline strcpy then strcat (REPNE SCASB / MOVSW / MOVSB) of two DGROUP strings. */
static void join_path(uint8_t *path, const uint8_t *directory, const uint8_t *name)
{
    unsigned n = 0;
    unsigned i = 0;

    do {
        path[n] = directory[n];
    } while (directory[n++] != 0);
    --n;
    do {
        path[n++] = name[i];
    } while (name[i++] != 0);
}

/* Message `text` at (0, 0) in colour 15, a feedback tone, a key, then exit to DOS. */
static void fatal_message(uint16_t text)
{
    W1C_CALL(w1c_setup_message_g2)(0, 0, text, 0xf, 0);
    W1C_CALL(w1c_play_feedback_tone_g1)();
    W1C_CALL(w1c_wait_for_setup_key_g2)();
    W1C_CALL(w1c_exit_game_to_dos_g2)();
}

/* 11a6:01e2 load_world_resources. The 360 by 160 view picture (50ah) is allocated (video memory allowed first;
   failure shows message 61eh and exits), the faction set-up menu runs (its result is returned), disk 2 is asked
   for and the pointer hidden. The picture folder (ds:b2e8 + ds:063f) goes to ds:aa64; picture 2eeh is loaded
   from 646h (EGA, ds:8716 set) or 650h, its planes duplicated to 32ah (11a6:077c) and released; picture 3fch from
   65bh or 666h, then its mask 2ech built (17f0:0662, data 41ah, key 0 or 0Dh). Unless ds:2472 is set the near
   step 11a6:0388 runs; the 224 by 160 picture 32ah is blitted to the screen (880eh) at (408, 5); the map loads
   (failure: message 672h and exit) and the pointer comes back. `folder` is the name at ds:063f. */
int16_t w1_load_world_resources_r9h(const uint8_t *ega, const uint8_t *no_scenery, uint8_t *path,
                                    const uint8_t *save_directory, const uint8_t *folder)
{
    int16_t result;

    W1C_CALL(w1c_allow_video_memory_g13)(0x50a);
    if (W1C_CALL(w1c_allocate_picture_r9h)(0x50a, 0x168, 0xa0) == 0) {
        fatal_message(0x61e);
    }
    result = W1C_CALL(w1c_open_faction_setup_menu_r9h)();
    W1C_CALL(w1c_wait_for_resource_disk_g1)(2);
    W1C_CALL(w1c_hide_pointer_g1)();
    join_path(path, save_directory, folder);
    if (W1C_CALL(w1c_load_packed_picture_r9h)(0x2ee, 0xaa64, word_at(ega) != 0 ? 0x646 : 0x650) != 0) {
        (void)W1C_CALL(w1c_duplicate_planar_word_g4)(0x2ee, 0x32a);
        (void)W1C_CALL(w1c_release_picture_r9h)(0x2ee);
    }
    if (W1C_CALL(w1c_load_packed_picture_r9h)(0x3fc, 0xaa64, word_at(ega) != 0 ? 0x65b : 0x666) != 0) {
        W1C_CALL(w1c_build_planar_picture_mask_g4)(0x2ec, 0x3fc, 0x41a, word_at(ega) != 0 ? 0 : 0xd);
    }
    if (word_at(no_scenery) == 0) {
        W1C_CALL(w1c_world_step_11a6_0388_r9h)();
    }
    W1C_CALL(w1c_blit_g2)(0x32a, 0, 0, 0xe0, 0xa0, 0x880e, 0x198, 5);
    if (W1C_CALL(w1c_load_illuria_map_r9h)() == 0) {
        fatal_message(0x672);
    }
    W1C_CALL(w1c_restore_pointer_g1)();
    return result;
}
