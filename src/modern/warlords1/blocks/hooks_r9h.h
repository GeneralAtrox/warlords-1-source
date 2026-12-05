#ifndef WARLORDS1_HOOKS_R9H_H
#define WARLORDS1_HOOKS_R9H_H
#include <stdint.h>
#include "block_hooks.h"

/* Original callees of the round 9 batch h rebuilds (hooks_r9h.c defines them). The checks pin most of them to a
   RETF (or MOV AX,[seeded word]; RETF) stub, so only their calls and arguments are compared. */

/* 3845:0064 initialize_campaign_display */
W1C_CALLEE(void, w1c_build_display_row_offsets_r9h, (int16_t stride, int16_t rows, int16_t group, int16_t step));
W1C_CALLEE(void, w1c_initialize_pixel_packing_r9h, (uint16_t shift));
W1C_CALLEE(void, w1c_set_video_mode_r9h, (uint16_t mode));
W1C_CALLEE(void, w1c_update_mismatch_mask_r9h, (uint16_t target));
/* 1a12:0214 redraw_tactical_view: its near helpers */
W1C_CALLEE(void, w1c_draw_viewport_terrain_r9h, (void));
W1C_CALLEE(void, w1c_draw_ground_items_r9h, (int16_t x, int16_t y));
W1C_CALLEE(void, w1c_draw_visible_armies_r9h, (int16_t x, int16_t y));
W1C_CALLEE(void, w1c_keyboard_focus_action_r9h, (void));
/* 11a6:01e2 load_world_resources */
W1C_CALLEE(uint16_t, w1c_allocate_picture_r9h, (uint16_t picture, int16_t width, uint16_t height));
W1C_CALLEE(int16_t, w1c_open_faction_setup_menu_r9h, (void));
W1C_CALLEE(uint16_t, w1c_load_packed_picture_r9h, (uint16_t picture, uint16_t directory, uint16_t name));
W1C_CALLEE(uint16_t, w1c_release_picture_r9h, (uint16_t picture));
W1C_CALLEE(int16_t, w1c_load_illuria_map_r9h, (void));
W1C_CALLEE(void, w1c_world_step_11a6_0388_r9h, (void));
/* 1260:0004 launch_dos_game */
W1C_CALLEE(int16_t, w1c_probe_memory_369d_0008_r9h, (void));
W1C_CALLEE(int16_t, w1c_measure_cpu_speed_r9h, (void));
W1C_CALLEE(int16_t, w1c_speaker_timing_scale_r9h, (void));
W1C_CALLEE(void, w1c_puts_r9h, (uint16_t text));
W1C_CALLEE(int16_t, w1c_configure_video_adapter_r9h, (uint16_t adapter));
W1C_CALLEE(void, w1c_initialize_campaign_display_r9h, (int16_t index));
W1C_CALLEE(void, w1c_run_launch_setup_r9h, (void));
W1C_CALLEE(void, w1c_init_kybd_int_r9h, (void));
W1C_CALLEE(void, w1c_init_brk_int_r9h, (void));
W1C_CALLEE(void, w1c_init_err_int_r9h, (void));
W1C_CALLEE(void, w1c_initialize_save_directory_r9h, (void));
W1C_CALLEE(void, w1c_initialize_sound_services_r9h, (void));
W1C_CALLEE(void, w1c_load_interface_pictures_r9h, (void));
W1C_CALLEE(void, w1c_initialize_bitmap_fonts_r9h, (void));
W1C_CALLEE(void, w1c_initialize_pointer_r9h, (uint64_t *rectangle, int16_t mouse));
W1C_CALLEE(void, w1c_end_human_turn_r9h, (void));
#endif
