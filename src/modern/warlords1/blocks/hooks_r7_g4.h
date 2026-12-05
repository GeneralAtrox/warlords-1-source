#ifndef WARLORDS1_HOOKS_R7_G4_H
#define WARLORDS1_HOOKS_R7_G4_H
#include <stdint.h>
#include "block_hooks.h"

/* Original callees of the round 7 group 4 rebuilds (hooks_r7_g4.c defines them). A DGROUP address the original
   passes on (a global, a string in the data segment or a local in the caller's stack frame) is a plain word. */

/* 1000:008e scans the eight saved-game slots (defined with the ready-environment rebuilds). */
W1C_CALLEE(void, w1c_scan_saved_game_slots_env, (void));
/* 109f:004a and 109f:0108: load or save the selected slot (slot at ds:a6b8); both answer 1. */
W1C_CALLEE(uint16_t, w1c_load_selected_save_slot_g4, (void));
W1C_CALLEE(uint16_t, w1c_save_selected_game_slot_g4, (void));
/* 109f:01a5 reads the saved game named at ds:9dfc: 0 when it cannot open the file, 2 for a file that is not
   version 2; 109f:07b4 writes it: 0 when the write fails. */
W1C_CALLEE(int16_t, w1c_read_saved_game_g4, (void));
W1C_CALLEE(int16_t, w1c_write_saved_game_g4, (void));
/* 39e5:201c strcpy, 39e5:1fdc strcat (destination, source), 39e5:2ed0 remove (name). */
W1C_CALLEE(uint16_t, w1c_strcpy_g4, (uint16_t destination, uint16_t source));
W1C_CALLEE(uint16_t, w1c_strcat_g4, (uint16_t destination, uint16_t source));
W1C_CALLEE(int16_t, w1c_remove_file_g4, (uint16_t name));
/* 3587:0138 draws a text (x, y, text address); 1312:2016 shows a war notice (text address or 0) and waits for a key. */
W1C_CALLEE(int16_t, w1c_draw_text_word_g4, (int16_t x, int16_t y, uint16_t text));
W1C_CALLEE(void, w1c_draw_war_notice_g4, (uint16_t text));
/* 16e8:0504 edits a text in place (text, x, y, length, 0x79, normal font, cursor font); answers the ending key. */
W1C_CALLEE(int16_t, w1c_edit_board_text_g4, (uint16_t text, uint16_t x, uint16_t y, uint16_t length, uint16_t argument,
                                              uint16_t font_a, uint16_t font_b));
/* 1000:048e refreshes the save picker's controls for a mode; 1000:0214 probes the resource disks (a bit mask). */
W1C_CALLEE(void, w1c_refresh_save_slot_controls_g4, (uint16_t mode));
W1C_CALLEE(uint16_t, w1c_probe_resource_disk_g4, (void));
/* 3435:0020, 34b7:033c, 17f0:051e: build a window rectangle at a stack address, move it to the screen, test the pointer;
   3232:000e orders the tactical player pixel. */
W1C_CALLEE(uint16_t, w1c_set_rectangle_word_g4, (uint16_t rectangle, uint16_t x, uint16_t y, uint16_t width, uint16_t height));
W1C_CALLEE(void, w1c_rectangle_to_screen_word_g4, (uint16_t rectangle));
W1C_CALLEE(int16_t, w1c_pointer_in_rectangle_word_g4, (uint16_t rectangle));
W1C_CALLEE(void, w1c_order_player_pixel_g4, (uint16_t event));
W1C_CALLEE(void, w1c_end_human_turn_g4, (void));
/* 12ea:000a loads a packed picture file (picture descriptor address, directory string, name address); 11a6:047a remaps a
   picture's colours with a table (both defined with the ready-environment rebuilds). */
W1C_CALLEE(int16_t, w1c_load_packed_picture_env, (uint16_t picture, const uint8_t *path, uint16_t name));
W1C_CALLEE(void, w1c_remap_planar_picture_colors_env, (uint16_t picture, uint16_t table));
/* 17f0:0662 builds a mask picture from a source picture (mask, source, mask data, key colour); 17f0:000a sets the
   cursor's picture source (picture, transparent colour, video preference). */
W1C_CALLEE(void, w1c_build_planar_picture_mask_g4, (uint16_t mask, uint16_t source, uint16_t data, uint16_t key));
W1C_CALLEE(void, w1c_set_cursor_source_g4, (uint16_t picture, uint16_t colour, uint16_t preference));
/* 11a6:077c copies a picture onto another, 3845:094e frees a picture's planes, 3845:029e (re)allocates them for a size,
   3845:09f2 lets a picture use video memory (all with picture descriptor addresses). */
W1C_CALLEE(uint16_t, w1c_duplicate_planar_word_g4, (uint16_t source, uint16_t destination));
W1C_CALLEE(uint16_t, w1c_release_planes_word_g4, (uint16_t picture));
W1C_CALLEE(uint16_t, w1c_allocate_planar_word_g4, (uint16_t picture, uint16_t width, uint16_t height));
W1C_CALLEE(void, w1c_allow_video_word_g4, (uint16_t picture));
/* 109f:0f9c loads the Illuria map, 26d5:0008 opens the faction setup menu, 11a6:0388 loads the combat pictures,
   11a6:0008 aborts on a resource error (a message address). */
W1C_CALLEE(uint16_t, w1c_load_illuria_map_g4, (void));
W1C_CALLEE(uint16_t, w1c_open_faction_setup_menu_g4, (void));
W1C_CALLEE(uint16_t, w1c_load_combat_pictures_g4, (void));
W1C_CALLEE(void, w1c_abort_on_resource_error_g4, (uint16_t message));
/* 1304:000a opens a file by a far name pointer (the name's block, flags), 1304:0070 reads (handle, far buffer offset and
   segment, count), 1304:003d closes; 39e5:256e is the file's length (DX:AX), 39e5:25e0 allocates count * size bytes
   of far memory (DX:AX, 0 when it fails), 39e5:09fa prints a formatted message (text address, then its arguments);
   12b7:0002 relocates the driver image; 12b7:012e loads it (answers 1 or 0); the driver's entry is called through the
   far pointer at ds:d1cc. */
W1C_CALLEE(uint16_t, w1c_dos_open_g4, (const uint8_t *name, uint16_t flags));
W1C_CALLEE(uint16_t, w1c_dos_read_g4, (uint16_t handle, uint16_t offset, uint16_t segment, uint16_t count));
W1C_CALLEE(uint16_t, w1c_dos_close_g4, (uint16_t handle));
W1C_CALLEE(uint32_t, w1c_file_length_g4, (uint16_t handle));
W1C_CALLEE(uint32_t, w1c_far_allocate_g4, (uint16_t count_low, uint16_t count_high, uint16_t size));
W1C_CALLEE(void, w1c_error_print_g4, (uint16_t text, ...));
W1C_CALLEE(void, w1c_relocate_sound_driver_g4, (void));
W1C_CALLEE(uint16_t, w1c_load_sound_driver_g4, (void));
W1C_CALLEE(void, w1c_sound_driver_entry_g4, (void));
/* 1fac:00f8 plays a sampled effect; 12b7:023c sends a driver command, 12b7:01fc polls the driver's voices (a bit mask). */
W1C_CALLEE(void, w1c_play_sampled_effect_g4, (int16_t effect));
W1C_CALLEE(void, w1c_send_sound_command_g4, (int16_t command));
W1C_CALLEE(uint16_t, w1c_poll_sound_voices_g4, (void));
#endif
