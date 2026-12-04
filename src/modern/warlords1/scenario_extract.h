/* Builds the SCENARIO.DAT contents from an unpacked Warlords I load module. */
#ifndef WARLORDS1_SCENARIO_EXTRACT_H
#define WARLORDS1_SCENARIO_EXTRACT_H

#include "scenario_buf.h"

/* Fills s->out with the scenario tables. s->im, size, ed and ds must be set.
   Returns 1 on success, 0 with s->error set otherwise. */
int sc_extract(W1Scen *s);

/* The text extensions from W1LIBTXT onward; called by sc_extract. */
void sc_extract_text(W1Scen *s);

#endif
