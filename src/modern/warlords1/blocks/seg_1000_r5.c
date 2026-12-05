#include <stdint.h>

#include "hooks_r5g1.h"

/* 1000:0214. Probe the resource disk: for each of three marker files, the disk path (ds:b2e8) followed by the
   marker name is built in the buffer at ds:9596 and opened with its mode string (fopen, 39e5:0696); a file that
   opens is closed at once (fclose, 39e5:059a). Returns bit 0, 1 and 2 for the markers that opened, in order.
   `markers` is the DGROUP block from ds:00d6: names at +0, +0a, +14h and mode strings at +7, +11h, +1bh. */
static void build_path(uint8_t *buffer, const uint8_t *disk_path, const uint8_t *name)
{
    uint16_t i = 0, j = 0;

    while ((buffer[i] = disk_path[i]) != 0) {
        i++;
    }
    while ((buffer[i + j] = name[j]) != 0) {
        j++;
    }
}

uint8_t w1_probe_resource_disk(const uint8_t *disk_path, const uint8_t *markers, uint8_t *buffer)
{
    static const uint8_t name_at[3] = {0x00, 0x0a, 0x14};
    static const uint8_t mode_at[3] = {0x07, 0x11, 0x1b};
    uint8_t found = 0;
    int k;

    for (k = 0; k < 3; k++) {
        uint16_t stream;

        build_path(buffer, disk_path, markers + name_at[k]);
        stream = W1C_CALL(w1c_fopen_g1)(buffer, (uint8_t *)markers + mode_at[k]);
        if (stream != 0) {
            found = (uint8_t)(found | (1u << k));
            W1C_CALL(w1c_fclose_g1)(stream);
        }
    }
    return found;
}
