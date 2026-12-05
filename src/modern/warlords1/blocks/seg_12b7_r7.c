#include <stdint.h>

#include "block_words.h"
#include "hooks_r7_g4.h"

/* Sound driver loading (segment 12b7), round 7 group 4. */

/* 12b7:012e. Opens the driver file (the name at ds:0ac4, flags 2) with 1304:000a; a negative handle prints message
   0acb with it and answers 0. The file's length (39e5:256e) is allocated in far memory (39e5:25e0, length, 1) and
   the pointer is kept at ds:b70e (offset) and ds:b710 (segment); no memory prints 0aec with the length and answers
   0. The whole file is read into it (1304:0070) and closed (1304:003d); a short read prints 0b05 and answers 0.
   Last the entry table is relocated (12b7:0002) and 1 comes back. `image` is the two words at ds:b70e and `name` the
   string at ds:0ac4 (all calls original). */
uint16_t w1_load_sound_driver_image(uint8_t *image, const uint8_t *name)
{
    int16_t handle = (int16_t)W1C_CALL(w1c_dos_open_g4)(name, 2);
    uint32_t length;
    uint32_t memory;
    uint16_t count;

    if (handle < 0) {
        W1C_CALL(w1c_error_print_g4)(0x0acbu, (uint16_t)handle);
        return 0;
    }
    length = W1C_CALL(w1c_file_length_g4)((uint16_t)handle);
    memory = W1C_CALL(w1c_far_allocate_g4)((uint16_t)length, (uint16_t)(length >> 16), 1);
    w1b_put(image, 0xb70eu, 0xb70eu, (uint16_t)memory);
    w1b_put(image, 0xb70eu, 0xb710u, (uint16_t)(memory >> 16));
    if (memory == 0) {
        W1C_CALL(w1c_error_print_g4)(0x0aecu, (uint16_t)length, (uint16_t)(length >> 16));
        return 0;
    }
    count = W1C_CALL(w1c_dos_read_g4)((uint16_t)handle, w1b_word(image, 0xb70eu, 0xb70eu),
                                      w1b_word(image, 0xb70eu, 0xb710u), (uint16_t)length);
    W1C_CALL(w1c_dos_close_g4)((uint16_t)handle);
    if ((uint16_t)length != count) {
        W1C_CALL(w1c_error_print_g4)(0x0b05u);
        return 0;
    }
    W1C_CALL(w1c_relocate_sound_driver_g4)();
    return 1;
}

/* 12b7:01e8. Loads the driver image (12b7:012e, original); answers 0 when that fails, else calls the driver's
   initialisation through the far pointer at ds:d1cc (set by the relocation) and answers 1. */
uint16_t w1_load_and_initialize_sound_driver(void)
{
    if (W1C_CALL(w1c_load_sound_driver_g4)() == 0) {
        return 0;
    }
    W1C_CALL(w1c_sound_driver_entry_g4)();
    return 1;
}
