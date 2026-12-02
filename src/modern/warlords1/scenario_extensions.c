#include "scenario_extensions.h"
#include <string.h>

int w1_read_scenario_extension(FILE *file, const char tag[8], void *out, uint16_t size)
{
    if (!file || !tag || (!out && size)) return -1;
    long first = ftell(file);
    if (first < 0 || fseek(file, 0, SEEK_END)) return -1;
    long end = ftell(file);
    int result = -1;
    if (end >= first && !fseek(file, first, SEEK_SET)) {
        long pos = first;
        for (;;) {
            if (pos == end) { result = 0; break; }
            unsigned char header[10];
            if (fread(header, 1, sizeof header, file) != sizeof header) break;
            pos += (long)sizeof header;
            uint16_t length = (uint16_t)(header[8] | (uint16_t)header[9] << 8);
            if (length > end - pos) break;
            if (!memcmp(header, tag, 8)) {
                if (length == size && (!size || fread(out, 1, size, file) == size)) result = 1;
                break;
            }
            pos += length;
            if (fseek(file, pos, SEEK_SET)) break;
        }
    }
    if (fseek(file, first, SEEK_SET)) return -1;
    return result;
}
