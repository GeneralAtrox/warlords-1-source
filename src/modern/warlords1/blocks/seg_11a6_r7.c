#include <stdint.h>

#include "block_words.h"
#include "hooks_r5g1.h"
#include "hooks_r5_g2.h"
#include "hooks_r6_g2.h"
#include "hooks_r6g1.h"
#include "hooks_r7_g4.h"

/* Start-up resource loaders (segment 11a6), round 7 group 4. The work path is ds:aa64 and the save directory
   ds:b2e8; picture descriptors, file names and colour tables are DGROUP addresses the callees reach themselves. */

/* The work path becomes the save directory followed by the folder string (strcpy then strcat, inline in the original). */
static void build_resource_path(uint8_t *path, const uint8_t *directory, const uint8_t *folder)
{
    uint16_t at = 0;
    uint16_t i = 0;

    while ((path[at] = directory[at]) != 0) {
        ++at;
    }
    while ((path[at + i] = folder[i]) != 0) {
        ++i;
    }
}

/* 11a6:0008. Sounds the tone, writes the message (a text address) to the setup screen at 0,0 in colour 15
   (16e8:022a), waits for a setup key (16e8:082e) and leaves the game for DOS (1260:033c); all original. */
void w1_abort_on_resource_error(uint16_t message)
{
    W1C_CALL(w1c_play_feedback_tone_g1)();
    W1C_CALL(w1c_setup_message_g2)(0, 0, message, 0xf, 0);
    W1C_CALL(w1c_wait_for_setup_key_g2)();
    W1C_CALL(w1c_exit_game_to_dos_g2)();
}

/* 11a6:0388. When the resource-disk word (ds:8708) is set the disk 2 prompt runs (1000:059c). The path becomes the
   save directory and "picts\" (ds:06aa); COMBAT2 (ds:06b1) loads into picture 03de and, when it did, its mask 02ea is
   built from it (17f0:0662, mask data ds:04ce, key 0); COMBAT1 (ds:06bd) loads into 03c0. On EGA (ds:8716 zero) 03c0
   is remapped with the table at ds:06ca and 03de with ds:06ea. Answers 1. `disk` is ds:8708, `vga` ds:8716, `path`
   ds:aa64 (80 bytes), `directory` ds:b2e8 and `folder` the string at ds:06aa. */
int16_t w1_load_retail_combat_pictures(const uint8_t *disk, const uint8_t *vga, uint8_t *path,
                                       const uint8_t *directory, const uint8_t *folder)
{
    if (w1b_word(disk, 0x8708u, 0x8708u) != 0) {
        W1C_CALL(w1c_wait_for_resource_disk_g1)(2);
    }
    build_resource_path(path, directory, folder);
    if (W1C_CALL(w1c_load_packed_picture_env)(0x03deu, path, 0x06b1u) != 0) {
        W1C_CALL(w1c_build_planar_picture_mask_g4)(0x02eau, 0x03deu, 0x04ceu, 0);
    }
    W1C_CALL(w1c_load_packed_picture_env)(0x03c0u, path, 0x06bdu);
    if (w1b_word(vga, 0x8716u, 0x8716u) == 0) {
        W1C_CALL(w1c_remap_planar_picture_colors_env)(0x03c0u, 0x06cau);
        W1C_CALL(w1c_remap_planar_picture_colors_env)(0x03deu, 0x06eau);
    }
    return 1;
}

/* 11a6:005a. The path becomes the save directory and "picts\" (ds:05a0). MOUSE (ds:05a7) loads into picture 02ee, is
   remapped with ds:0580 on EGA (ds:8716 zero), copied to 0438 (11a6:077c) and its planes freed; a failed load or copy
   leaves the game (1260:033c). CURS (ds:05b1) loads into 0348 and, when it did, its mask 02e6 is built (mask data
   0366, key 13). FONTS (ds:05ba) and FANT (ds:05c4) load into 0456 and 0474; if either fails the resource error
   (ds:05cd) aborts. The cursor source becomes picture 0438 (colour 9, preference 1); on EGA both font pictures
   are remapped with ds:05fe. SCENERY (ds:05e5, EGA ds:05f1) loads into 02ee, is copied to 0528 and freed.
   `vga` is ds:8716, `path` ds:aa64 (80 bytes), `directory` ds:b2e8 and `folder` the string at ds:05a0. */
void w1_load_interface_pictures(const uint8_t *vga, uint8_t *path, const uint8_t *directory, const uint8_t *folder)
{
    int16_t ega = w1b_word(vga, 0x8716u, 0x8716u) == 0;

    build_resource_path(path, directory, folder);
    if (W1C_CALL(w1c_load_packed_picture_env)(0x02eeu, path, 0x05a7u) == 0) {
        W1C_CALL(w1c_exit_game_to_dos_g2)();
    } else {
        if (w1b_word(vga, 0x8716u, 0x8716u) == 0) {
            W1C_CALL(w1c_remap_planar_picture_colors_env)(0x02eeu, 0x0580u);
        }
        if (W1C_CALL(w1c_duplicate_planar_word_g4)(0x02eeu, 0x0438u) == 0) {
            W1C_CALL(w1c_exit_game_to_dos_g2)();
        }
        W1C_CALL(w1c_release_planes_word_g4)(0x02eeu);
    }
    if (W1C_CALL(w1c_load_packed_picture_env)(0x0348u, path, 0x05b1u) != 0) {
        W1C_CALL(w1c_build_planar_picture_mask_g4)(0x02e6u, 0x0348u, 0x0366u, 0x0du);
    }
    if (W1C_CALL(w1c_load_packed_picture_env)(0x0456u, path, 0x05bau) == 0 ||
        W1C_CALL(w1c_load_packed_picture_env)(0x0474u, path, 0x05c4u) == 0) {
        W1C_CALL(w1c_abort_on_resource_error_g4)(0x05cdu);
    }
    W1C_CALL(w1c_set_cursor_source_g4)(0x0438u, 9, 1);
    if (w1b_word(vga, 0x8716u, 0x8716u) == 0) {
        W1C_CALL(w1c_remap_planar_picture_colors_env)(0x0474u, 0x05feu);
        W1C_CALL(w1c_remap_planar_picture_colors_env)(0x0456u, 0x05feu);
    }
    if (W1C_CALL(w1c_load_packed_picture_env)(0x02eeu, path, w1b_word(vga, 0x8716u, 0x8716u) == 0 ? 0x05f1u : 0x05e5u) != 0) {
        W1C_CALL(w1c_duplicate_planar_word_g4)(0x02eeu, 0x0528u);
        W1C_CALL(w1c_release_planes_word_g4)(0x02eeu);
    }
    (void)ega;
}
