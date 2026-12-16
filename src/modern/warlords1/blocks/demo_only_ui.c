#include <stdint.h>

#include "block_hooks.h"
#include "block_words.h"
#include "hooks_r5g1.h"

/* Warlords I Demo 1.02 board routines whose evidence label matches a compiled Retail 2.10 routine but whose
   bodies differ (relocated DGROUP globals, removed checks or stubbed bodies). Each is checked against
   WARDEMO.EXE by its row in research/check-specs-demo.tsv. Callees run as the Demo originals. */

int16_t w1_clear_attack_selection_marker(uint8_t *selection_phase);

/* 1000:a756 (15 bytes). Erase the tactical selection marker (1000:8a68) and clear the selection phase word at
   ds:2b4c; returns 1. The Retail routine (1b90:0970) does the same with its phase word at ds:342a, so the Demo
   passes its own word to the Retail C. */
int16_t w1_demo_clear_attack_selection_marker(uint8_t *selection_phase)
{
    return w1_clear_attack_selection_marker(selection_phase);
}

/* 1000:9f32 (6 bytes: push bp, mov ax 1, pop bp, retf). The Demo's battle backdrop preparation is an empty
   body that only returns 1; the Retail routine at 1ae7:04d2 draws the terrain backdrop. */
int16_t w1_demo_prepare_battle_backdrop(void)
{
    return 1;
}

/* 1000:8b3a (75 bytes). Read the BIOS tick count (2fac:7f2e mode 0) and, when it is later than the stored count
   (high word compared signed, low word unsigned), keep it in ds:2676/2678, step the frame counter ds:268c
   modulo 8 and advance the marker frame (1000:8b86) with the new counter. Unlike Retail 19d8:010a there is no
   midnight check and an equal or earlier count is skipped. `marker` is the DGROUP block from 0x2676. */
void w1_demo_tick_board_marker_animation(uint8_t *marker)
{
    uint8_t ticks[4];
    uint16_t stored_low, counter;
    int16_t high, stored_high;

    W1C_CALL(w1c_bios_ticks_g1)(0, ticks);
    high = (int16_t)w1b_word(ticks, 0u, 2u);
    stored_low = w1b_word(marker, 0x2676u, 0x2676u);
    stored_high = (int16_t)w1b_word(marker, 0x2676u, 0x2678u);
    if (high < stored_high || (high == stored_high && w1b_word(ticks, 0u, 0u) <= stored_low)) {
        return;
    }
    w1b_put(marker, 0x2676u, 0x2676u, w1b_word(ticks, 0u, 0u));
    w1b_put(marker, 0x2676u, 0x2678u, (uint16_t)high);
    counter = (uint16_t)((w1b_word(marker, 0x2676u, 0x268cu) + 1u) & 7u);
    w1b_put(marker, 0x2676u, 0x268cu, counter);
    W1C_CALL(w1c_advance_marker_frame_g1)(counter);
}
