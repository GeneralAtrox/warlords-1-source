#include <stdint.h>

#include "block_words.h"

/* Demo 1.02 board control-table getters (1000:4514..1000:46f0, 28 bytes each). Each fills the shared board
   control descriptor at DGROUP 1282h (Retail: 1a8ah) with four near words, the button table, the pointer-area
   table and the two count words, and returns 1282h. The Demo tables differ from Retail's in every operand, so
   these are Demo code, not wrappers of blocks/seg_155c.c. Entries without a Retail evidence label are named by
   their button table. */
#define W1_DEMO_DESCRIPTOR 0x1282u

static uint16_t demo_control_table(uint8_t *descriptor, uint16_t buttons, uint16_t areas, uint16_t button_count,
                                   uint16_t area_count)
{
    w1b_put(descriptor, W1_DEMO_DESCRIPTOR, 0x1282u, buttons);
    w1b_put(descriptor, W1_DEMO_DESCRIPTOR, 0x1284u, areas);
    w1b_put(descriptor, W1_DEMO_DESCRIPTOR, 0x1286u, button_count);
    w1b_put(descriptor, W1_DEMO_DESCRIPTOR, 0x1288u, area_count);
    return W1_DEMO_DESCRIPTOR;
}

/* 1000:4514 */
uint16_t w1_demo_get_main_board_control_table(uint8_t *descriptor)
{
    return demo_control_table(descriptor, 0x0b36u, 0x0be6u, 0x0d7au, 0x0d78u);
}

/* 1000:4530 */
uint16_t w1_demo_get_city_production_control_table(uint8_t *descriptor)
{
    return demo_control_table(descriptor, 0x1144u, 0x11b2u, 0x1262u, 0x1264u);
}

/* 1000:454c */
uint16_t w1_demo_get_sage_advice_control_table(uint8_t *descriptor)
{
    return demo_control_table(descriptor, 0x0d7cu, 0x121eu, 0x122au, 0x122cu);
}

/* 1000:4568 */
uint16_t w1_demo_get_construction_confirmation_control_table(uint8_t *descriptor)
{
    return demo_control_table(descriptor, 0x0dd4u, 0x121eu, 0x1246u, 0x1248u);
}

/* 1000:4584 */
uint16_t w1_demo_get_altar_confirmation_control_table(uint8_t *descriptor)
{
    return demo_control_table(descriptor, 0x0e9au, 0x121eu, 0x122eu, 0x1230u);
}

/* 1000:45a0 */
uint16_t w1_demo_get_throne_confirmation_control_table(uint8_t *descriptor)
{
    return demo_control_table(descriptor, 0x0f1eu, 0x121eu, 0x1232u, 0x1234u);
}

/* 1000:45bc */
uint16_t w1_demo_get_raze_confirmation_control_table(uint8_t *descriptor)
{
    return demo_control_table(descriptor, 0x0edcu, 0x121eu, 0x1236u, 0x1238u);
}

/* 1000:45d8 */
uint16_t w1_demo_get_disband_confirmation_control_table(uint8_t *descriptor)
{
    return demo_control_table(descriptor, 0x0e16u, 0x121eu, 0x123au, 0x123cu);
}

/* 1000:45f4 */
uint16_t w1_demo_get_paid_hero_offer_control_table(uint8_t *descriptor)
{
    return demo_control_table(descriptor, 0x0e58u, 0x121eu, 0x124au, 0x124cu);
}

/* 1000:4610 */
uint16_t w1_demo_get_quit_confirmation_controls(uint8_t *descriptor)
{
    return demo_control_table(descriptor, 0x0f60u, 0x121eu, 0x123eu, 0x1240u);
}

/* 1000:462c */
uint16_t w1_demo_get_hatreds_report_control_table(uint8_t *descriptor)
{
    return demo_control_table(descriptor, 0x0fa2u, 0x121eu, 0x1242u, 0x1244u);
}

/* 1000:4648 */
uint16_t w1_demo_get_object_list_control_table(uint8_t *descriptor)
{
    return demo_control_table(descriptor, 0x1010u, 0x121eu, 0x124eu, 0x1250u);
}

/* 1000:4664 */
uint16_t w1_demo_get_city_production_notice_control_table(uint8_t *descriptor)
{
    return demo_control_table(descriptor, 0x107eu, 0x121eu, 0x1252u, 0x1254u);
}

/* 1000:4680 */
uint16_t w1_demo_get_about_board_control_table(uint8_t *descriptor)
{
    return demo_control_table(descriptor, 0x10d6u, 0x121eu, 0x1256u, 0x1258u);
}

/* 1000:469c */
uint16_t w1_demo_get_surrender_offer_control_table(uint8_t *descriptor)
{
    return demo_control_table(descriptor, 0x0fceu, 0x121eu, 0x125au, 0x125cu);
}

/* 1000:46b8 */
uint16_t w1_demo_get_city_unit_description_control_table(uint8_t *descriptor)
{
    return demo_control_table(descriptor, 0x1118u, 0x121eu, 0x125eu, 0x1260u);
}

/* 1000:46d4 */
uint16_t w1_demo_get_save_load_control_table(uint8_t *descriptor)
{
    return demo_control_table(descriptor, 0x0c58u, 0x121eu, 0x0d76u, 0x1266u);
}

/* 1000:46f0 */
uint16_t w1_demo_get_hero_name_control_table(uint8_t *descriptor)
{
    return demo_control_table(descriptor, 0x0c16u, 0x121eu, 0x1268u, 0x126au);
}

/* 1fb6:e338 and 1fb6:e36c. Screen to window coordinates: the word at DGROUP a0c6h (Retail: ae2eh) points at
   the active drawing context, whose words +2 and +4 are the window origin; both are subtracted from the
   first two words of the point or rectangle, wrapping at 16 bits. `dgroup` is the DGROUP bytes from a0c6h. */
#define W1_DEMO_ACTIVE_CONTEXT 0xa0c6u

static void demo_screen_to_window(uint8_t *point, const uint8_t *dgroup)
{
    const uint16_t context = w1b_word(dgroup, W1_DEMO_ACTIVE_CONTEXT, W1_DEMO_ACTIVE_CONTEXT);
    const uint16_t x = w1b_word(point, 0, 0);
    const uint16_t y = w1b_word(point, 0, 2);

    w1b_put(point, 0, 0, (uint16_t)(x - w1b_word(dgroup, W1_DEMO_ACTIVE_CONTEXT, (uint16_t)(context + 2u))));
    w1b_put(point, 0, 2, (uint16_t)(y - w1b_word(dgroup, W1_DEMO_ACTIVE_CONTEXT, (uint16_t)(context + 4u))));
}

void w1_demo_screen_point_to_window(uint8_t *point, const uint8_t *dgroup)
{
    demo_screen_to_window(point, dgroup);
}

void w1_demo_screen_rectangle_to_window(uint8_t *rectangle, const uint8_t *dgroup)
{
    demo_screen_to_window(rectangle, dgroup);
}
