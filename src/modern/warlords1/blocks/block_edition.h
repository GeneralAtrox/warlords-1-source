#ifndef W1_BLOCK_EDITION_H
#define W1_BLOCK_EDITION_H

/* Linker operands for the same instruction or field in the two DOS builds.
   The compare target picks one edition for both the baseline and mutants.
   Never translate a pointer read from game memory a second time. */
#ifdef W1C_DEMO_102
#define W1C_ADDR(retail, demo) (demo)
#define W1C_GAME_EDITION W1_DEMO_102
#else
#define W1C_ADDR(retail, demo) (retail)
#define W1C_GAME_EDITION W1_RETAIL_210
#endif

#define W1C_SCREEN W1C_ADDR(0x880eu, 0x7cd4u)
#define W1C_TACTICAL W1C_ADDR(0x050au, 0x04cau)
#define W1C_TERRAIN W1C_ADDR(0x0528u, 0x04e8u)
#define W1C_ARMIES W1C_ADDR(0x03fcu, 0x03bcu)
#define W1C_ARMY_MASK W1C_ADDR(0x041au, 0x03dau)
#define W1C_STRATEGIC W1C_ADDR(0x032au, 0x02eau)
#define W1C_MARKER_BACKUP W1C_ADDR(0x340cu, 0x2b10u)
#define W1C_ARMY_SEG W1C_ADDR(0x38f4, 0x33c3)
#define W1C_MAP_SEG W1C_ADDR(0x309d, 0x2b6c)

#endif
