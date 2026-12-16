#include <stdint.h>

#include "block_words.h"

/* 155c: each routine fills the shared board control descriptor at DGROUP 1a8a (four near pointers: button
   table, pointer-area table, and the two count words) and returns its offset. */
#define W1_CONTROL_TABLE(name, buttons, areas, button_count, area_count) \
uint16_t name(uint8_t *descriptor) \
{ \
    w1b_put(descriptor, 0x1a8au, 0x1a8au, buttons); \
    w1b_put(descriptor, 0x1a8au, 0x1a8cu, areas); \
    w1b_put(descriptor, 0x1a8au, 0x1a8eu, button_count); \
    w1b_put(descriptor, 0x1a8au, 0x1a90u, area_count); \
    return 0x1a8au; \
}

/* 155c:000e */
W1_CONTROL_TABLE(w1_get_main_board_control_table, 0x0da4u, 0x0e54u, 0x0ff0u, 0x0feeu)
/* 155c:002a */
W1_CONTROL_TABLE(w1_get_city_production_control_table, 0x1886u, 0x18f4u, 0x1a6au, 0x1a6cu)
/* 155c:0046 */
W1_CONTROL_TABLE(w1_get_sage_advice_control_table, 0x0ff2u, 0x1972u, 0x1a26u, 0x1a28u)
/* 155c:0062 */
W1_CONTROL_TABLE(w1_get_construction_confirmation_control_table, 0x104au, 0x1972u, 0x1a42u, 0x1a44u)
/* 155c:007e */
W1_CONTROL_TABLE(w1_get_altar_confirmation_control_table, 0x1110u, 0x1972u, 0x1a2au, 0x1a2cu)
/* 155c:009a */
W1_CONTROL_TABLE(w1_get_throne_confirmation_control_table, 0x1194u, 0x1972u, 0x1a2eu, 0x1a30u)
/* 155c:00b6 */
W1_CONTROL_TABLE(w1_get_raze_confirmation_control_table, 0x1152u, 0x1972u, 0x1a32u, 0x1a34u)
/* 155c:00d2 */
W1_CONTROL_TABLE(w1_get_disband_confirmation_control_table, 0x108cu, 0x1972u, 0x1a36u, 0x1a38u)
/* 155c:00ee */
W1_CONTROL_TABLE(w1_get_paid_hero_offer_control_table, 0x10ceu, 0x1972u, 0x1a46u, 0x1a48u)
/* 155c:010a */
W1_CONTROL_TABLE(w1_get_quit_confirmation_controls, 0x11d6u, 0x1972u, 0x1a3au, 0x1a3cu)
/* 155c:0126 */
W1_CONTROL_TABLE(w1_get_hatreds_report_control_table, 0x1218u, 0x1972u, 0x1a3eu, 0x1a40u)
/* 155c:0142 */
W1_CONTROL_TABLE(w1_get_object_list_control_table, 0x1286u, 0x1972u, 0x1a4au, 0x1a4cu)
/* 155c:015e */
W1_CONTROL_TABLE(w1_get_city_production_notice_control_table, 0x12f4u, 0x1972u, 0x1a4eu, 0x1a50u)
/* 155c:017a */
W1_CONTROL_TABLE(w1_get_about_board_control_table, 0x134cu, 0x1972u, 0x1a52u, 0x1a54u)
/* 155c:0196 */
W1_CONTROL_TABLE(w1_get_surrender_offer_control_table, 0x1244u, 0x1972u, 0x1a56u, 0x1a58u)
/* 155c:01b2 */
W1_CONTROL_TABLE(w1_get_city_unit_description_control_table, 0x138eu, 0x1972u, 0x1a5au, 0x1a5cu)
/* 155c:01ce */
W1_CONTROL_TABLE(w1_get_retail_stack_report_control_table, 0x1558u, 0x1972u, 0x1a62u, 0x1a64u)
/* 155c:01ea */
W1_CONTROL_TABLE(w1_get_retail_options_control_table, 0x1634u, 0x1972u, 0x1a66u, 0x1a68u)
/* 155c:0206 */
W1_CONTROL_TABLE(w1_get_vector_review_control_table, 0x140eu, 0x13bau, 0x1a5eu, 0x1a60u)
/* 155c:0222 */
W1_CONTROL_TABLE(w1_get_save_load_control_table, 0x0eceu, 0x1972u, 0x0fecu, 0x1a6eu)
/* 155c:023e */
W1_CONTROL_TABLE(w1_get_hero_name_control_table, 0x0e8cu, 0x1972u, 0x1a70u, 0x1a72u)
/* 155c:025a */
W1_CONTROL_TABLE(w1_get_retail_hero_report_control_table, 0x1980u, 0x1a04u, 0x1a20u, 0x1a22u)
