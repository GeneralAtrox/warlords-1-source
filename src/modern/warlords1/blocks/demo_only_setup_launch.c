#include <stdint.h>

#include "block_hooks.h"
#include "block_io.h"

/* Demo 1.02 start-up, resource loading and exit (segment 1000). The Demo loads LBM pictures through its own
   loader (2fac:290a) and keeps other DGROUP offsets, switches and callees than Retail 2.10, so this is Demo C.
   Every callee runs as the original code. */
W1C_CALLEE_HOOK(void, w1c_d3c_set_video_mode, (uint16_t mode))
W1C_CALLEE_HOOK(void, w1c_d3c_shut_down_sound, (void))
W1C_CALLEE_HOOK(void, w1c_d3c_remove_keyboard_vector, (void))
W1C_CALLEE_HOOK(void, w1c_d3c_remove_break_vector, (void))
W1C_CALLEE_HOOK(void, w1c_d3c_remove_error_vector, (void))
W1C_CALLEE_HOOK(void, w1c_d3c_release_effect_samples, (void))
W1C_CALLEE_HOOK(void, w1c_d3c_program_speaker_timer, (uint16_t first, uint16_t second))
W1C_CALLEE_HOOK(void, w1c_d3c_set_speaker_enabled, (uint16_t enabled))
W1C_CALLEE_HOOK(void, w1c_d3c_release_picture_planes, (void))
W1C_CALLEE_HOOK(void, w1c_d3c_release_pointer_background, (void))
W1C_CALLEE_HOOK(void, w1c_d3c_exit, (uint16_t code))
W1C_CALLEE_HOOK(void, w1c_d3c_allow_video_memory, (uint16_t picture))
W1C_CALLEE_HOOK(int16_t, w1c_d3c_load_lbm_picture, (uint16_t picture, uint16_t name))
W1C_CALLEE_HOOK(void, w1c_d3c_build_picture_mask, (uint16_t mask, uint16_t source, uint16_t data, uint16_t key))
W1C_CALLEE_HOOK(void, w1c_d3c_exit_game_to_dos, (void))
W1C_CALLEE_HOOK(void, w1c_d3c_set_cursor_source, (uint16_t picture, uint16_t colour, uint16_t preference))
W1C_CALLEE_HOOK(int16_t, w1c_d3c_allocate_picture, (uint16_t picture, int16_t width, int16_t height))
W1C_CALLEE_HOOK(void, w1c_d3c_draw_text_at, (int16_t column, int16_t row, uint16_t text, int16_t colour, int16_t flags))
W1C_CALLEE_HOOK(void, w1c_d3c_play_tone, (void))
W1C_CALLEE_HOOK(void, w1c_d3c_wait_for_setup_key, (void))
W1C_CALLEE_HOOK(void, w1c_d3c_apply_palette, (uint16_t palette))
W1C_CALLEE_HOOK(void, w1c_d3c_toggle_observe, (uint16_t flag))
W1C_CALLEE_HOOK(void, w1c_d3c_hide_pointer, (void))
W1C_CALLEE_HOOK(void, w1c_d3c_restore_pointer, (void))
W1C_CALLEE_HOOK(void, w1c_d3c_blit, (uint16_t source, uint16_t sx, uint16_t sy, uint16_t width, uint16_t height,
                                     uint16_t destination, uint16_t dx, uint16_t dy))
W1C_CALLEE_HOOK(int16_t, w1c_d3c_load_illuria_map, (void))

#define DEMO_EGA_FLAG 0x7bdcu

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

static void put_word(uint8_t *at, uint16_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
}

/* Demo 1000:2360 (83 bytes). Text mode 3 (2fac:39a0), sound services off, the keyboard, break and error vectors
   restored, effect samples released, the speaker timer programmed with 2, 2 and disabled, flagged picture planes
   and the pointer background released, then exit(0) (2fac:52ca). */
void w1_demo_exit_game_to_dos(void)
{
    W1C_CALL(w1c_d3c_set_video_mode)(3);
    W1C_CALL(w1c_d3c_shut_down_sound)();
    W1C_CALL(w1c_d3c_remove_keyboard_vector)();
    W1C_CALL(w1c_d3c_remove_break_vector)();
    W1C_CALL(w1c_d3c_remove_error_vector)();
    W1C_CALL(w1c_d3c_release_effect_samples)();
    W1C_CALL(w1c_d3c_program_speaker_timer)(2, 2);
    W1C_CALL(w1c_d3c_set_speaker_enabled)(0);
    W1C_CALL(w1c_d3c_release_picture_planes)();
    W1C_CALL(w1c_d3c_release_pointer_background)();
    W1C_CALL(w1c_d3c_exit)(0);
}

/* The name of an LBM picture: the first name when the EGA flag (ds:7bdc) is set, else the second. */
static uint16_t pick_name(const uint8_t *ega, uint16_t ega_name, uint16_t vga_name)
{
    return word_at(ega) != 0 ? ega_name : vga_name;
}

/* Demo 1000:186c (174 bytes). The pointer picture ds:03f8 may use video memory (2fac:203e); the picture ds:0308
   is loaded from ds:0520 and masked into ds:02c4 with data ds:0326 and key 0Dh. Then ds:03f8, ds:0416 and ds:0434
   are loaded by the EGA flag ds:7bdc (names 529h/533h, 53eh/548h, 553h/55ch); the first failure exits to DOS
   (1000:2360). Last the pointer takes its source from ds:03f8, colour 9, preference 1 (1000:6d66). */
void w1_demo_load_interface_pictures(const uint8_t *ega)
{
    W1C_CALL(w1c_d3c_allow_video_memory)(0x03f8);
    (void)W1C_CALL(w1c_d3c_load_lbm_picture)(0x0308, 0x0520);
    W1C_CALL(w1c_d3c_build_picture_mask)(0x02c4, 0x0308, 0x0326, 0x0d);
    if (W1C_CALL(w1c_d3c_load_lbm_picture)(0x03f8, pick_name(ega, 0x0529, 0x0533)) != 0 ||
        W1C_CALL(w1c_d3c_load_lbm_picture)(0x0416, pick_name(ega, 0x053e, 0x0548)) != 0 ||
        W1C_CALL(w1c_d3c_load_lbm_picture)(0x0434, pick_name(ega, 0x0553, 0x055c)) != 0) {
        W1C_CALL(w1c_d3c_exit_game_to_dos)();
    }
    W1C_CALL(w1c_d3c_set_cursor_source)(0x03f8, 9, 1);
}

/* A fatal resource message: `text` at the top left in colour 0Fh, the tone, a key, then exit to DOS. */
static void fatal_message(uint16_t text)
{
    W1C_CALL(w1c_d3c_draw_text_at)(0, 0, text, 0x0f, 0);
    W1C_CALL(w1c_d3c_play_tone)();
    W1C_CALL(w1c_d3c_wait_for_setup_key)();
    W1C_CALL(w1c_d3c_exit_game_to_dos)();
}

/* Masks a loaded picture: key 0 with the EGA flag set, else 0Dh. */
static void mask_picture(const uint8_t *ega, uint16_t mask, uint16_t source, uint16_t data)
{
    W1C_CALL(w1c_d3c_build_picture_mask)(mask, source, data, word_at(ega) != 0 ? 0 : 0x0d);
}

/* Demo 1000:191a (551 bytes). Allocates the 168h by A0h board picture ds:04ca (message 566h and exit when that
   fails). Every faction becomes human (control ds:7358 0) at level 3 (ds:7368), then levels 0 and 3 become 1,
   level 1 becomes 0 and faction 4 a computer. The palette (0), observe flag ds:17a6 (cleared, then toggled)
   and, with the pointer hidden, the LBM pictures by the EGA flag ds:7bdc: ds:039e (masked into ds:02c8 with
   ds:048e when loaded), ds:0380, ds:03bc (masked into ds:02ca with ds:03da), ds:02ea (blitted through ds:99c0 to
   the screen ds:7cd4 at 198h, 5), ds:04e8 (message 5feh and exit when it fails), then the ILLURIA map (message 61dh
   and exit when it fails). Answers 1. */
int16_t w1_demo_load_world_resources(const uint8_t *ega, uint8_t *control, uint8_t *level, uint8_t *observe)
{
    int i;

    W1C_CALL(w1c_d3c_allow_video_memory)(0x04ca);
    if (W1C_CALL(w1c_d3c_allocate_picture)(0x04ca, 0x168, 0xa0) == 0) {
        fatal_message(0x0566);
    }
    for (i = 7; i >= 0; --i) {
        put_word(level + 2 * i, 3);
        put_word(control + 2 * i, 0);
    }
    put_word(level + 2, 0);
    put_word(level + 6, 1);
    put_word(level, 1);
    put_word(control + 8, 1);
    W1C_CALL(w1c_d3c_apply_palette)(0);
    put_word(observe, 0);
    W1C_CALL(w1c_d3c_toggle_observe)(0x17a6);
    W1C_CALL(w1c_d3c_hide_pointer)();
    if (W1C_CALL(w1c_d3c_load_lbm_picture)(0x039e, pick_name(ega, 0x0587, 0x0593)) == 0) {
        mask_picture(ega, 0x02c8, 0x039e, 0x048e);
    }
    (void)W1C_CALL(w1c_d3c_load_lbm_picture)(0x0380, pick_name(ega, 0x05a0, 0x05ac));
    if (W1C_CALL(w1c_d3c_load_lbm_picture)(0x03bc, pick_name(ega, 0x05b9, 0x05c4)) == 0) {
        mask_picture(ega, 0x02ca, 0x03bc, 0x03da);
    }
    W1C_CALL(w1c_d3c_allow_video_memory)(0x02ea);
    (void)W1C_CALL(w1c_d3c_load_lbm_picture)(0x02ea, pick_name(ega, 0x05d0, 0x05da));
    W1C_CALL(w1c_d3c_blit)(0x02ea, 0, 0, 0xe0, 0xa0, 0x7cd4, 0x198, 5);
    W1C_CALL(w1c_d3c_allow_video_memory)(0x04e8);
    if (W1C_CALL(w1c_d3c_load_lbm_picture)(0x04e8, pick_name(ega, 0x05e5, 0x05f1)) != 0) {
        fatal_message(0x05fe);
    }
    if (W1C_CALL(w1c_d3c_load_illuria_map)() == 0) {
        fatal_message(0x061d);
    }
    W1C_CALL(w1c_d3c_restore_pointer)();
    return 1;
}
