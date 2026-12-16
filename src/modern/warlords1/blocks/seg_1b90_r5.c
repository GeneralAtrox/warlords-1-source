#include <stdint.h>
#include "block_edition.h"

#include "block_words.h"
#include "hooks_r5_g2.h"

/* Board marker drawing (segment 1b90). */

/* 1b90:0caa. Put back the 32 by 9 background saved at the strategic focus marker: one blit (ds:a6b0) of picture
   340ch rectangle (0, 0, 32, 9) to the screen picture 880eh at x = (ae26 * 2 + 19bh) with the low three bits
   cleared, y = ae28 + 7. `focus` is the DGROUP block from 0xae26 (the two focus words ae26 and ae28). */
int16_t w1_erase_strategic_focus_marker(const uint8_t *focus)
{
    W1C_CALL(w1c_blit_g2)(W1C_MARKER_BACKUP, 0, 0, 0x20, 9, W1C_SCREEN,
                          (uint16_t)((uint16_t)(w1b_word(focus, 0xae26u, 0xae26u) * 2u + 0x19bu) & 0xfff8u),
                          (uint16_t)(w1b_word(focus, 0xae26u, 0xae28u) + 7u));
    return 1;
}

/* 1b90:0096. Seed the C random generator from the run-time clock: 39e5:27d4 gives the low word (and fills a 4-byte
   value), kept at ds:aa42, then 39e5:2c80 (srand) takes it. */
void w1_seed_turn_random_generator(uint8_t *saved_seed)
{
    uint8_t value[4] = {0};
    const uint16_t seed = W1C_CALL(w1c_runtime_time_g2)(value);

    saved_seed[0] = (uint8_t)seed;
    saved_seed[1] = (uint8_t)(seed >> 8);
    W1C_CALL(w1c_srand_g2)(seed);
}

/* 1b90:0970. Erase the tactical selection marker (19d8:0038) and clear the selection phase word at ds:342a. Returns 1. */
int16_t w1_clear_attack_selection_marker(uint8_t *selection_phase)
{
    W1C_CALL(w1c_erase_marker_g2)();
    selection_phase[0] = 0;
    selection_phase[1] = 0;
    return 1;
}

/* The faction's marker ink: word 342ch + 2 * faction (word 7ea6) when the display mode word 8716h is zero, else the
   table 343ch + 2 * faction. `palettes` is the DGROUP block from 0x342c. */
static uint16_t marker_ink(const uint8_t *palettes, const uint8_t *faction, const uint8_t *mode)
{
    const uint16_t base = w1b_word(mode, 0, 0) == 0 ? 0x342cu : 0x343cu;

    return w1b_word(palettes, 0x342cu, (uint16_t)(base + 2u * w1b_word(faction, 0, 0)));
}

/* 1b90:09a0. Register the selected army's marker (type 1, 19d8:001a) in the faction's ink at (x, y) and advance its
   animation (19d8:0056). Returns 1. */
int16_t w1_draw_selected_army_marker(uint16_t x, uint16_t y, const uint8_t *palettes, const uint8_t *faction,
                                     const uint8_t *mode)
{
    W1C_CALL(w1c_record_marker_g2)(x, y, 1, marker_ink(palettes, faction, mode));
    W1C_CALL(w1c_settle_marker_g2)();
    return 1;
}

/* 1b90:09de. The same for the selected group's marker (type 2). */
int16_t w1_draw_selected_group_marker(uint16_t x, uint16_t y, const uint8_t *palettes, const uint8_t *faction,
                                      const uint8_t *mode)
{
    W1C_CALL(w1c_record_marker_g2)(x, y, 2, marker_ink(palettes, faction, mode));
    W1C_CALL(w1c_settle_marker_g2)();
    return 1;
}
