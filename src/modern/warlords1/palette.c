#include "palette.h"

#include <string.h>

int w1_read_palette_tables(FILE *file, W1PaletteTables *tables)
{
    W1PaletteTables fresh;
    char header[8];
    if (!file || fread(header, 1, sizeof(header), file) != sizeof(header) ||
        memcmp(header, "W1VIDEO1", sizeof(header)) != 0 ||
        fread(&fresh, 1, sizeof(fresh), file) != sizeof(fresh))
        return 0;
    *tables = fresh;
    return 1;
}

void w1_apply_game_palette(const W1PaletteTables *tables, unsigned palette, int vga_enabled,
                           W1SetVgaColor set_color, void *display)
{
    int color;
    if (!vga_enabled || palette >= 4)
        return;
    for (color = 15; color >= 0; --color) {
        unsigned index = (unsigned)(color < 8 ? color : color + 8);
        set_color(display, index, tables->colors[palette][color]);
    }
}
