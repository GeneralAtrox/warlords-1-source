#include <stdint.h>
#include "block_edition.h"

#include "block_hooks.h"
#include "block_io.h"
#include "block_words.h"

/* Functions that take their inputs in registers or call register-convention callees, checked with the spec's
   reg:R= and ret=R setup tokens and `regs=` callees (tools/check_calls.py, tools/check_hooks.py). The register
   inputs are explicit C arguments here. */

/* 368a:0010 _setIntr (AL = vector, DS:DX = new handler, DS:DI = where the old vector goes, all in registers):
   INT 21h AH=35h, the old vector's offset and segment stored at DS:DI, then INT 21h AH=25h. */
void w1_setIntr(uint16_t ax, uint16_t ds, uint16_t dx, uint8_t *saved)
{
    W1DosRegs regs = {0};
    regs.ax = (uint16_t)(0x3500u | (ax & 0xffu));
    w1_interrupt(0x21, &regs);
    saved[0] = (uint8_t)regs.bx;
    saved[1] = (uint8_t)(regs.bx >> 8);
    saved[2] = (uint8_t)regs.es;
    saved[3] = (uint8_t)(regs.es >> 8);
    regs.ax = (uint16_t)(0x2500u | (ax & 0xffu));
    regs.ds = ds;
    regs.dx = dx;
    w1_interrupt(0x21, &regs);
}

/* 369d:01ab (DX = an index register port, the result in CF): select register 0Fh, save the data port's value,
   write 66h, read it back after a delay, restore the saved value. CF is set when the read-back is not 66h. */
uint16_t w1_probe_video_controller_register(uint16_t port)
{
    uint8_t saved, back;
    w1_port_out(port, 0x0f, 1);
    saved = (uint8_t)w1_port_in((uint16_t)(port + 1u), 1);
    w1_port_out((uint16_t)(port + 1u), 0x66, 1);
    back = (uint8_t)w1_port_in((uint16_t)(port + 1u), 1);
    w1_port_out((uint16_t)(port + 1u), saved, 1);
    return back != 0x66;
}

/* _setIntr and the probe as original register-convention callees. */
W1C_CALLEE_HOOK(void, w1c_set_intr_g5, (uint16_t ax, uint16_t ds, uint16_t dx, uint16_t di))
W1C_CALLEE_HOOK(uint16_t, w1c_probe_video_register_g5, (uint16_t port))

/* 39d7:0030: once (flag byte ds:89f2 clear), set the flag and install the code segment's timer handler at
   offset 8 for INT 08h, the old vector going to the code segment's words at offset 4. */
void w1_install_interrupt_handler_once(uint8_t *installed, uint16_t code_segment)
{
    (void)code_segment;
    if (installed[0] != 0) {
        return;
    }
    installed[0] = 1;
    W1C_CALL(w1c_set_intr_g5)(8, W1C_ADDR(code_segment, 0x1fac), W1C_ADDR(8, 0x5056), W1C_ADDR(4, 0x5052));
}

/* 39d7:0057: when the flag byte is 1, clear it and put back the INT 08h vector saved at the code segment's
   offset 4. */
void w1_clear_interrupt_install_flag_and_call_dos(uint8_t *installed, const uint8_t *saved)
{
    W1DosRegs regs = {0};
    if (installed[0] != 1) {
        return;
    }
    installed[0] = 0;
    regs.ax = 0x2508;
    regs.dx = w1b_word(saved, 0, 0);
    regs.ds = w1b_word(saved, 0, 2);
    w1_interrupt(0x21, &regs);
}

/* 3845:02fa: every pixel of a width by height rectangle through the pixel read (ds:b7e0) and write (ds:cc84)
   callbacks, row by row; counts are unsigned and run while the count before the decrement is non-zero. */
W1C_CALLEE_HOOK(uint16_t, w1c_get_pixel_g5, (uint16_t picture, uint16_t x, uint16_t y))
W1C_CALLEE_HOOK(uint16_t, w1c_put_pixel_g5, (uint16_t picture, uint16_t x, uint16_t y, uint16_t ink))

void w1_copy_all_picture_pixels(uint16_t source, uint16_t source_x, uint16_t source_y, uint16_t width,
                                uint16_t height, uint16_t destination, uint16_t destination_x,
                                uint16_t destination_y)
{
    while (height-- != 0) {
        uint16_t x = source_x, to_x = destination_x, count = width;
        while (count-- != 0) {
            uint16_t ink = W1C_CALL(w1c_get_pixel_g5)(source, x++, source_y);
            (void)W1C_CALL(w1c_put_pixel_g5)(destination, to_x++, destination_y, ink);
        }
        source_y++;
        destination_y++;
    }
}

/* 369d:0085: pick the start-up display configuration (the argument overrides, 0 or 6 or 9 up asks the BIOS:
   INT 10h 1A00h display combination, INT 10h 12h/10h EGA information, the ROM byte at F000:C000, the CRTC
   probe 369d:01ab) and set the display flags in ds:8704-871b; returns the configuration code. The memory tier
   ds:8706 is clamped to at most 7 on the shared exit. */
#define VIDEO 0x8704u

static void set_flag(uint8_t *video, uint16_t address)
{
    w1b_put(video, VIDEO, address, 1);
}

static uint16_t clamp_tier(uint8_t *video, uint16_t code)
{
    if ((int16_t)w1b_word(video, VIDEO, 0x8706) >= 7) {
        w1b_put(video, VIDEO, 0x8706, 7);
    }
    return code;
}

uint16_t w1_configure_startup_video_adapter(uint16_t mode, uint8_t *video, const uint8_t *rom)
{
    W1DosRegs regs = {0};
    uint8_t display;
    regs.ax = 0x1a00;
    w1_interrupt(0x10, &regs);
    display = (uint8_t)regs.bx;
    if ((regs.ax & 0xffu) == 0x1a && (display == 7 || display == 8)) {
        set_flag(video, 0x8716);
    }
    switch (mode) {
    case 0:
        goto plain;
    case 1:
    case 2:
        set_flag(video, 0x8712);
        set_flag(video, 0x8710);
        return clamp_tier(video, mode);
    case 8:
        set_flag(video, 0x871a);
        return clamp_tier(video, 8);
    case 5:
        goto ega;
    case 3:
        goto mcga;
    case 4:
        goto vga;
    case 7:
        goto unknown;
    default:
        break;
    }
    regs.ax = 0x1a00;
    w1_interrupt(0x10, &regs);
    display = (uint8_t)regs.bx;
    if ((regs.ax & 0xffu) == 0x1a) {
        if (display == 7 || display == 8) {
            set_flag(video, 0x8716);
            set_flag(video, 0x8712);
            set_flag(video, 0x8710);
            return clamp_tier(video, 0);
        }
        if (display == 0xa || display == 0xb || display == 0xc) {
            goto ega;
        }
    }
    regs.ax = (uint16_t)(0x1200u | (regs.ax & 0xffu));
    regs.bx = (uint16_t)((regs.bx & 0xff00u) | 0x10u);
    regs.cx = 0;
    w1_interrupt(0x10, &regs);
    if (regs.cx == 0) {
        if ((rom[0]) != 0x21) {
            if (W1C_CALL(w1c_probe_video_register_g5)(0x3d4)) {
                goto unknown;
            }
            goto vga;
        }
        goto mcga;
    }
plain:
    set_flag(video, 0x8712);
    set_flag(video, 0x8710);
    return clamp_tier(video, 0);
ega:
    set_flag(video, 0x8714);
    set_flag(video, 0x8710);
    return 5;
mcga:
    set_flag(video, 0x870a);
    w1b_put(video, VIDEO, 0x8706, (uint16_t)(w1b_word(video, VIDEO, 0x8706) - 1u));
    if ((int16_t)w1b_word(video, VIDEO, 0x8704) <= 0xf0) {
        set_flag(video, 0x8708);
    }
    if ((int16_t)w1b_word(video, VIDEO, 0x8704) < 0x170 || mode == 4) {
        set_flag(video, 0x870c);
        goto vga;
    }
    set_flag(video, 0x8710);
    set_flag(video, 0x870e);
    return 3;
unknown:
    set_flag(video, 0x8718);
    return clamp_tier(video, 7);
vga:
    set_flag(video, 0x871a);
    return clamp_tier(video, 4);
}

/* 1260:033c: leave the game for DOS. Every step is an original callee: restore the screen (12ab:00b4), sound
   off (3947:0008 with 3, 1224:01b5), the keyboard, Ctrl-Break and critical-error vectors (368a:0068, 00be, 0116),
   the drawing state (1fac:023c, 1fac:0088 with 2, 2, 1fac:0064 with 0), 11a6:0032, the pointer (17f0:05fa), the
   farewell text at ds:090c (39e5:09fa) and the run-time's exit(0) (39e5:019c), which ends in INT 21h 4Ch. */
W1C_CALLEE_HOOK(void, w1c_exit_restore_screen_g5, (void))
W1C_CALLEE_HOOK(void, w1c_exit_sound_mode_g5, (uint16_t mode))
W1C_CALLEE_HOOK(void, w1c_exit_sound_services_g5, (void))
W1C_CALLEE_HOOK(void, w1c_exit_keyboard_vector_g5, (void))
W1C_CALLEE_HOOK(void, w1c_exit_break_vector_g5, (void))
W1C_CALLEE_HOOK(void, w1c_exit_error_vector_g5, (void))
W1C_CALLEE_HOOK(void, w1c_exit_drawing_g5, (void))
W1C_CALLEE_HOOK(void, w1c_exit_drawing_pair_g5, (uint16_t first, uint16_t second))
W1C_CALLEE_HOOK(void, w1c_exit_drawing_word_g5, (uint16_t value))
W1C_CALLEE_HOOK(void, w1c_exit_resources_g5, (void))
W1C_CALLEE_HOOK(void, w1c_exit_pointer_g5, (void))
W1C_CALLEE_HOOK(void, w1c_exit_print_g5, (uint16_t text, ...))
W1C_CALLEE_HOOK(void, w1c_exit_runtime_g5, (uint16_t code))

void w1_exit_game_to_dos(void)
{
    W1C_CALL(w1c_exit_restore_screen_g5)();
    W1C_CALL(w1c_exit_sound_mode_g5)(3);
    W1C_CALL(w1c_exit_sound_services_g5)();
    W1C_CALL(w1c_exit_keyboard_vector_g5)();
    W1C_CALL(w1c_exit_break_vector_g5)();
    W1C_CALL(w1c_exit_error_vector_g5)();
    W1C_CALL(w1c_exit_drawing_g5)();
    W1C_CALL(w1c_exit_drawing_pair_g5)(2, 2);
    W1C_CALL(w1c_exit_drawing_word_g5)(0);
    W1C_CALL(w1c_exit_resources_g5)();
    W1C_CALL(w1c_exit_pointer_g5)();
    W1C_CALL(w1c_exit_print_g5)(0x90c);
    W1C_CALL(w1c_exit_runtime_g5)(0);
}
