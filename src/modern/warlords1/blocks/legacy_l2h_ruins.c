#include <stdint.h>

#include "block_words.h"
#include "hooks_r9e.h"

/* Legacy list 2h (retail 2.10): 2de9:0004 place_ruin_contents, block form from the disassembly (modern
   w1_place_ruin_contents takes the whole W1SavedGame and W1ScenarioSetup with its own generator). The dice
   1b90:0026 run as original code. Blocks: the tile map (segment word ds:9386h), the site-used bytes (segment word
   ds:9388h), the 40 site records at ds:7ec6h (28 bytes: x, y, name, kind +18h, item +19h, guardian +1ah) and the
   14 item records at ds:217eh (30 bytes: location +16h, site +18h). */
int16_t w1_place_ruin_contents_l2h(uint8_t *tiles, uint8_t *used, uint8_t *sites, uint8_t *items)
{
    for (int16_t s = 0; s < 40; ++s) {
        uint16_t x = w1b_word(sites, 0, (uint16_t)(28 * s));
        uint16_t y = w1b_word(sites, 0, (uint16_t)(28 * s + 2));

        tiles[(uint16_t)((uint16_t)(0xda * y + 2 * x) + 0x43)] &= 0x7f;
    }
    for (int16_t i = 0; i < 14; ++i) {
        uint16_t site;

        do {
            site = (uint16_t)W1C_CALL(w1c_dice_r9e)(1, 0x20, 7);
        } while (used[site] != 0);
        used[site] = 1;
        items[30 * i + 0x16] = 2;
        w1b_put(items, 0, (uint16_t)(30 * i + 0x18), site);
        sites[(uint16_t)(28 * site) + 0x18] = 4;
        sites[(uint16_t)(28 * site) + 0x19] = (uint8_t)i;
    }
    for (int16_t s = 8; s < 40; ++s) {
        if (used[s] == 0) {
            int8_t kind = (int8_t)W1C_CALL(w1c_dice_r9e)(1, 6, 4);

            sites[28 * s + 0x18] = (uint8_t)(kind > 8 ? 8 : kind);
            sites[28 * s + 0x19] = 0;
            used[s] = 1;
        }
    }
    for (int16_t s = 0; s < 8; ++s) {
        sites[28 * s + 0x1a] = 0;
    }
    for (int16_t s = 8; s < 40; ++s) {
        uint8_t *site = sites + 28 * s;
        int dragon = site[0x18] == 8;

        site[0x1a] = (uint8_t)(dragon ? W1C_CALL(w1c_dice_r9e)(1, 5, 4) : W1C_CALL(w1c_dice_r9e)(1, 9, 0));
        if (dragon && (s == 9 || s == 14 || s == 24 || s == 29) && (site[0x1a] == 5 || site[0x1a] == 8)) {
            ++site[0x1a];
        }
    }
    return 1;
}
