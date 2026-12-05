#include <stdint.h>

#include "block_hooks.h"
#include "hooks_r6_g3.h"

/* 352b:0040. Format a message (the format string and the stack words that follow it, here two) with the run-time's
   formatter 39e5:251c into a 160-byte local text and report it with 39e5:244e (puts to the standard output). */
void w1_format_and_report_diagnostic(const uint8_t *format, uint16_t first, uint16_t second)
{
    uint8_t text[160] = {0};
    uint8_t arguments[4];

    arguments[0] = (uint8_t)first;
    arguments[1] = (uint8_t)(first >> 8);
    arguments[2] = (uint8_t)second;
    arguments[3] = (uint8_t)(second >> 8);
    W1C_CALL(w1c_format_text_g3)(text, format, arguments);
    W1C_CALL(w1c_report_text_g3)(text);
}
