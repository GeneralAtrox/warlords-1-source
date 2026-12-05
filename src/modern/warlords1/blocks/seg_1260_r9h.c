#include <stdint.h>

#include "block_io.h"
#include "hooks_group2.h"
#include "hooks_r5_g2.h"
#include "hooks_r6_g2.h"
#include "hooks_r7_g4.h"
#include "hooks_r7_g7.h"
#include "hooks_r7_g8.h"
#include "hooks_r9h.h"

/* Start-up (segment 1260), round 9 batch h. */

W1C_CALLEE(void, w1c_exit_print_g5, (uint16_t text, ...));
W1C_CALLEE(void, w1c_exit_runtime_g5, (uint16_t code));
W1C_CALLEE(int16_t, w1c_ms_tolower_r9g, (int16_t c));
W1C_CALLEE(void, w1c_run_cursor_1698_0026_r9g, (uint16_t address));

static uint16_t word_at(const uint8_t *at)
{
    return (uint16_t)(at[0] | at[1] << 8);
}

static void put_word(uint8_t *at, uint16_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
}

/* The six usage lines (7beh..858h) and exit(1). */
static void usage(void)
{
    static const uint16_t lines[6] = {0x7be, 0x7d7, 0x7f0, 0x80b, 0x826, 0x858};
    int i;

    for (i = 0; i < 6; ++i) {
        W1C_CALL(w1c_puts_r9h)(lines[i]);
    }
    W1C_CALL(w1c_exit_runtime_g5)(1);
}

/* Parse argv[1..argc-1]: leading '-' and '/' skipped, then the first letter (run-time tolower): e (EGA off: 9e66h
   1 and the flag returned in *ega_off), l (2472h), t (2470h), x (246eh), s (sound toggle 1698:0026 on 208ch),
   w (9e66h 1), y (*mouse). Returns whether any switch was known. */
static int parse_switches(int16_t argc, const uint8_t *argv, uint8_t *display, uint8_t *switches,
                          int16_t *ega_off, int16_t *mouse)
{
    int any = 0;
    int16_t i;

    for (i = 1; i < argc; ++i) {
        const uint8_t *s = (const uint8_t *)w1_near_pointer(word_at(argv + 2 * i));

        while (*s == '-' || *s == '/') {
            ++s;
        }
        switch ((uint16_t)(W1C_CALL(w1c_ms_tolower_r9g)((int16_t)(int8_t)*s) - 0x65)) {
        case 0:
            any = 1;
            display[0] = 1;
            *ega_off = 1;
            break;
        case 7:
            any = 1;
            put_word(switches + 4, 1);
            break;
        case 14:
            any = 1;
            W1C_CALL(w1c_run_cursor_1698_0026_r9g)(0x208c);
            break;
        case 15:
            any = 1;
            put_word(switches + 2, 1);
            break;
        case 17:
            any = 1;
            display[0] = 1;
            break;
        case 18:
            any = 1;
            put_word(switches, 1);
            break;
        case 19:
            any = 1;
            *mouse = 1;
            break;
        default:
            break;
        }
    }
    return any;
}

/* 1260:0004 launch_dos_game (argc, argv). `display` is ds:9e66..9e67, `switches` ds:246e..2473, `cpu` ds:208a,
   `vga`/`ega` ds:8712/8716, `handler` ds:ae1e, `path` ds:aa64, `save_directory` ds:b2e8, `folder` ds:08a4,
   `size` ds:08d2 (width, height of the title picture 8ceh). Every callee is a logged original. */
void w1_launch_dos_game_r9h(int16_t argc, const uint8_t *argv, uint8_t *display, uint8_t *switches, uint8_t *cpu,
                            const uint8_t *vga, uint8_t *ega, uint8_t *handler, uint8_t *path,
                            const uint8_t *save_directory, const uint8_t *folder, const uint8_t *size)
{
    int16_t ega_off = 0;
    int16_t mouse = 0;
    uint64_t rectangle = 0;
    unsigned n = 0;
    unsigned i = 0;

    if (W1C_CALL(w1c_probe_memory_369d_0008_r9h)() == -1) {
        W1C_CALL(w1c_exit_print_g5)(0x796);
        W1C_CALL(w1c_exit_runtime_g5)(1);
    }
    put_word(cpu, (uint16_t)W1C_CALL(w1c_measure_cpu_speed_r9h)());
    (void)W1C_CALL(w1c_speaker_timing_scale_r9h)();
    display[0] = 1;
    put_word(switches, 0);
    put_word(switches + 2, 0);
    if (argc > 1 && !parse_switches(argc, argv, display, switches, &ega_off, &mouse)) {
        usage();
    }
    W1C_CALL(w1c_initialize_campaign_display_r9h)(W1C_CALL(w1c_configure_video_adapter_r9h)(display[0]));
    if (word_at(vga) == 0 && word_at(ega) == 0) {
        W1C_CALL(w1c_puts_r9h)(0x87e);
        W1C_CALL(w1c_exit_runtime_g5)(1);
    }
    W1C_CALL(w1c_run_launch_setup_r9h)();
    if (ega_off != 0) {
        put_word(ega, 0);
    }
    put_word(handler, word_at(vga) != 0 ? 0x02ea : 0x0090);
    put_word(handler + 2, 0x005f); /* the load image's segment word for 105fh */
    display[1] = 1;
    W1C_CALL(w1c_init_kybd_int_r9h)();
    W1C_CALL(w1c_init_brk_int_r9h)();
    W1C_CALL(w1c_init_err_int_r9h)();
    W1C_CALL(w1c_initialize_save_directory_r9h)();
    W1C_CALL(w1c_initialize_sound_services_r9h)();
    do {
        path[n] = save_directory[n];
    } while (save_directory[n++] != 0);
    --n;
    do {
        path[n++] = folder[i];
    } while (folder[i++] != 0);
    (void)W1C_CALL(w1c_load_packed_picture_r9h)(0x8ce, 0xaa64, 0x8ab);
    if (word_at(ega) == 0) {
        W1C_CALL(w1c_remap_planar_picture_colors_env)(0x8ce, 0x8ec);
    }
    W1C_CALL(w1c_flush_screen_g8)(3);
    W1C_CALL(w1c_blit_g2)(0x8ce, 0, 0, word_at(size), word_at(size + 2), 0x880e, 0, 0);
    (void)W1C_CALL(w1c_release_picture_r9h)(0x8ce);
    W1C_CALL(w1c_dispatch_sound_g7)(3);
    W1C_CALL(w1c_load_interface_pictures_r9h)();
    W1C_CALL(w1c_initialize_bitmap_fonts_r9h)();
    (void)W1C_CALL(w1c_set_rectangle_bounds_g2)(&rectangle, 0, 0, 9, 0xb); /* returns its rectangle */
    W1C_CALL(w1c_initialize_pointer_r9h)(&rectangle, mouse);
    if (display[0] == 2) {
        W1C_CALL(w1c_setup_message_g2)(0, 0, 0x8b4, 0xf, 0);
        W1C_CALL(w1c_wait_for_setup_key_g2)();
    }
    W1C_CALL(w1c_end_human_turn_r9h)();
    W1C_CALL(w1c_exit_game_to_dos_g2)();
}
