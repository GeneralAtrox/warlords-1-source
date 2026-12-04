#include "scenario_import.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "exe_unpack.h"
#include "scenario_extract.h"
#include "sha256.h"

#define MAX_EXE_SIZE 0x400000UL

typedef struct Edition {
    const char *name;
    uint32_t ds; /* data segment, relative to the beginning of the load module */
    const char *packed_hash;
    const char *image_hash;
} Edition;

static const Edition EDITIONS[2] = {
    {"retail 2.10", 0x44c00UL,
     "1b8b64ccfd5de177088307c42fdc654542f3672a1512b51a80533f195dd46679",
     "e1603229ffcd8d2c5e8fe52f9afef3f80dcd686d66f52a31b97d8a1566e86771"},
    {"demo 1.02", 0x3f8f0UL,
     "4bb3be33cb32a6e19018e303803ee2089778caec1bb94e9198f4d576e4dca852",
     "f4ebc76c885b1e2bcd8fb6aab83ea60a057c34d2566e92b90d7387168dfdfd02"}
};

static void say(char *message, size_t size, const char *text)
{
    if (message && size) {
        strncpy(message, text, size - 1);
        message[size - 1] = '\0';
    }
}

static int same_path(const char *a, const char *b)
{
    while (*a && *b) {
        char x = *a++, y = *b++;
        if (x >= 'A' && x <= 'Z') x = (char)(x + 32);
        if (y >= 'A' && y <= 'Z') y = (char)(y + 32);
        if (x == '\\') x = '/';
        if (y == '\\') y = '/';
        if (x != y) {
            return 0;
        }
    }
    return *a == *b;
}

static uint8_t *read_file(const char *path, uint32_t *size)
{
    FILE *f = fopen(path, "rb");
    long length;
    uint8_t *data;

    if (!f) {
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0 || (length = ftell(f)) < 0 ||
        (unsigned long)length > MAX_EXE_SIZE || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }
    data = (uint8_t *)malloc(length ? (size_t)length : 1);
    if (data && fread(data, 1, (size_t)length, f) != (size_t)length) {
        free(data);
        data = NULL;
    }
    fclose(f);
    *size = (uint32_t)length;
    return data;
}

/* The load module of a plain DOS executable: the bytes after the header. */
static int plain_module(const uint8_t *file, uint32_t size, W1ExeImage *out)
{
    uint32_t header;
    if (size < 32 || file[0] != 'M' || file[1] != 'Z') {
        return 0;
    }
    header = 16UL * (uint32_t)(file[8] | (file[9] << 8));
    if (header > size) {
        header = size;
    }
    out->data = (uint8_t *)file + header; /* a view, never freed */
    out->size = size - header;
    return 1;
}

int w1_import_scenario(const char *exe_path, const char *output_path,
                       char *message, size_t message_size)
{
    uint32_t size = 0;
    uint8_t *file;
    W1ExeImage view, unpacked, second;
    char packed_hex[65], image_hex[65];
    const char *error = NULL;
    int found = -1, owned = 0, i, ok = 0;
    W1Scen scen;
    FILE *out;

    if (same_path(exe_path, output_path)) {
        say(message, message_size, "The output path must be different from the original executable");
        return 0;
    }
    file = read_file(exe_path, &size);
    if (!file) {
        say(message, message_size, "The original program file could not be read.");
        return 0;
    }
    memset(&view, 0, sizeof(view));
    memset(&unpacked, 0, sizeof(unpacked));
    if (!plain_module(file, size, &view)) {
        say(message, message_size, "This is not a DOS program file. Expected the original DOS executable.");
        free(file);
        return 0;
    }
    w1_sha256_hex(file, size, packed_hex);
    w1_sha256_hex(view.data, view.size, image_hex);
    for (i = 0; i < 2 && found < 0; i++) {
        if (strcmp(packed_hex, EDITIONS[i].packed_hash) == 0) {
            /* The retail game is LZEXE packed; the demo is LZEXE then EXEPACK. */
            if (!w1_unpack_lzexe(file, size, &unpacked, &error)) {
                say(message, message_size, error);
                free(file);
                return 0;
            }
            if (i == 1) {
                if (!w1_unpack_exepack(&unpacked, &second, &error)) {
                    say(message, message_size, error);
                    w1_exe_image_free(&unpacked);
                    free(file);
                    return 0;
                }
                w1_exe_image_free(&unpacked);
                unpacked = second;
            }
            view = unpacked;
            owned = 1;
            w1_sha256_hex(view.data, view.size, image_hex);
            found = i;
        } else if (strcmp(image_hex, EDITIONS[i].image_hash) == 0) {
            found = i;
        }
        if (found >= 0 && strcmp(image_hex, EDITIONS[found].image_hash) != 0) {
            say(message, message_size, "The program could not be unpacked correctly.");
            if (owned) {
                w1_exe_image_free(&unpacked);
            }
            free(file);
            return 0;
        }
    }
    if (found < 0) {
        say(message, message_size, "This is not Warlords retail 2.10 or demo 1.02.");
        free(file);
        return 0;
    }
    memset(&scen, 0, sizeof(scen));
    scen.im = view.data;
    scen.size = view.size;
    scen.ed = found;
    scen.ds = EDITIONS[found].ds;
    if (!sc_extract(&scen)) {
        say(message, message_size, scen.error);
        free(scen.out);
        if (owned) {
            w1_exe_image_free(&unpacked);
        }
        free(file);
        return 0;
    }
    out = fopen(output_path, "wb");
    if (out) {
        ok = fwrite(scen.out, 1, scen.len, out) == scen.len;
        ok = (fclose(out) == 0) && ok;
    }
    if (!ok) {
        say(message, message_size, "The scenario tables could not be written.");
    } else {
        say(message, message_size, EDITIONS[found].name);
    }
    free(scen.out);
    if (owned) {
        w1_exe_image_free(&unpacked);
    }
    free(file);
    return ok;
}
