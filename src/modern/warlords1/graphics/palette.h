#ifndef WARLORDS1_PALETTE_H
#define WARLORDS1_PALETTE_H

#include <stdint.h>
#include <stdio.h>

typedef struct { uint8_t red, green, blue; } W1VgaColor;
typedef struct { W1VgaColor colors[4][16]; } W1PaletteTables;
typedef void (*W1SetVgaColor)(void *display, unsigned index, W1VgaColor color);

#ifdef __DOS__
void w1_set_vga_dac_color(unsigned index, W1VgaColor color);
#endif

int w1_read_palette_tables(FILE *file, W1PaletteTables *tables);
void w1_apply_game_palette(const W1PaletteTables *tables, unsigned palette, int vga_enabled,
                           W1SetVgaColor set_color, void *display);

#endif
