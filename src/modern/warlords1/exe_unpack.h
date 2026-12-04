/*
 * In-memory unpackers for the DOS executables the scenario importer reads:
 * LZEXE 0.90/0.91 and Microsoft EXEPACK. Each returns the load module, the
 * bytes that follow the EXE header paragraphs, as the program sees them in
 * memory before relocation. Relocation tables are not needed and are ignored.
 *
 * The importer is for the Windows build: the images are larger than 64 KB and
 * live in one heap block, which a 16-bit DOS build cannot address.
 */
#ifndef WARLORDS1_EXE_UNPACK_H
#define WARLORDS1_EXE_UNPACK_H

#include <stddef.h>
#include <stdint.h>

typedef struct W1ExeImage {
    uint8_t *data;   /* load module, heap block owned by the caller */
    uint32_t size;
    uint16_t cs;     /* entry point of the unpacked program, relative to data */
    uint16_t ip;
} W1ExeImage;

/* Both return 1 on success. On failure they return 0 and set *error to a
   fixed plain-language string. Free the result with w1_exe_image_free. */
int w1_unpack_lzexe(const uint8_t *file, uint32_t size, W1ExeImage *out, const char **error);
int w1_unpack_exepack(const W1ExeImage *packed, W1ExeImage *out, const char **error);
void w1_exe_image_free(W1ExeImage *image);

#endif
