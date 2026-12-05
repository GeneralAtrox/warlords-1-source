#include <stdint.h>

#include "block_io.h"
#include "hooks_r7_g5.h"
#include "hooks_r8c.h"

/* Board dialogs (segment 1312), round 8 batch c. */

static uint16_t w1_word(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static void w1_set_word(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

/* 1312:236e. Install the paid recruitment control table (155c:00ee) as the current one (word ds:9e74), draw the
   offer for `city` at `price` (1888:047e), set the modal words ds:0b94 = 1 and ds:0b9c = 0, and when the pointer
   test 17f0:0006 answers 0 make control 1 current (ds:9e70) and focus the pointer on it: the 22-byte record at
   the table's first word + 22 (1312:0ed8). All callees original. */
void w1_open_paid_hero_offer_r8c(int16_t city, int16_t price, uint8_t *controls, uint8_t *modal, uint8_t *nested,
                                 uint8_t *current)
{
    uint16_t table = W1C_CALL(w1c_paid_offer_controls_r8c)();

    w1_set_word(controls, table);
    W1C_CALL(w1c_draw_paid_hero_offer_r8c)(city, price);
    w1_set_word(modal, 1);
    w1_set_word(nested, 0);
    if (W1C_CALL(w1c_pointer_test_r8c)() == 0) {
        uint16_t records = w1_word((const uint8_t *)w1_near_pointer(table));

        w1_set_word(current, 1);
        W1C_CALL(w1c_focus_pointer_on_board_button_g5)((uint8_t *)w1_near_pointer((uint16_t)(records + 22)));
    }
}
