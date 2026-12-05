#include <stdint.h>

#include "hooks_r7_g8.h"

/* Window event helpers (segment 3457), over find_event (3457:006c, original). */

/* 3457:0028. Look for an event matching the selector and filter and copy it into the record without taking it
   out of the queue (consume 0). */
void w1_peek_window_event(uint16_t selector, uint16_t filter, uint8_t *event)
{
    (void)W1C_CALL(w1c_find_event_g3)(selector, filter, event, 0);
}

/* 3457:0040. Look for a matching event, taking it out of the queue, until one is found; after every miss the input
   cursor is refreshed (352b:003a). Returns the record's near address, which the caller passed in: `event_offset`
   is that address (the checker cannot give C a near address from a pointer). */
uint16_t w1_wait_for_window_event(uint16_t selector, uint16_t filter, uint16_t event_offset, uint8_t *event)
{
    while (W1C_CALL(w1c_find_event_g3)(selector, filter, event, 1) == 0) {
        W1C_CALL(w1c_refresh_input_cursor_g3)();
    }
    return event_offset;
}
