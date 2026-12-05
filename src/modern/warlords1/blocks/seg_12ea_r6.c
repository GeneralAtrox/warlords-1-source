#include <stdint.h>

#include "hooks_r6g1.h"

/* 12ea:0190. The retail build's packed picture loader entry: hands the picture, the directory string and the
   file name straight to 12ea:000a (original) and returns its answer. */
uint16_t w1_forward_retail_packed_picture_load(uint8_t *picture, const uint8_t *directory, const uint8_t *name)
{
    return W1C_CALL(w1c_load_packed_picture_g1)(picture, directory, name);
}
