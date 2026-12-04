/*
 * Builds the scenario tables straight from the owner's original program, so
 * the game needs neither Python nor Deark. Identical to what
 * tools/prepare_scenario.py writes. Windows build only: the unpacked program
 * is larger than 64 KB and is held in one heap block.
 */
#ifndef WARLORDS1_SCENARIO_IMPORT_H
#define WARLORDS1_SCENARIO_IMPORT_H

#include <stddef.h>

/* Reads WARLORDS.EXE (retail 2.10) or WARDEMO.EXE (demo 1.02) and writes the
   scenario tables to output_path. Returns 1 on success. On failure returns 0
   and puts a plain-language reason in message (when message_size > 0). */
int w1_import_scenario(const char *exe_path, const char *output_path,
                       char *message, size_t message_size);

#endif
