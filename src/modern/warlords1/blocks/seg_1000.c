#include <stdint.h>

/* 1000:0368. DGROUP b2e8 holds the configured disk path and f4 a fixed suffix (both NUL-terminated); the path
   buffer at 9596 receives the disk path followed by the suffix. */
void w1_build_resource_disk_path(const uint8_t *disk_path, uint8_t *path, const uint8_t *suffix)
{
    uint16_t length = 0;
    while ((path[length] = disk_path[length]) != 0) {
        ++length;
    }
    uint16_t at = 0;
    do {
        path[length + at] = suffix[at];
    } while (suffix[at++] != 0);
}
