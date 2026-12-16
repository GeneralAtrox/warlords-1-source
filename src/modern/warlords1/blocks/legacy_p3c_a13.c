#include <stdint.h>
#include "block_edition.h"
#include <string.h>

#include "block_hooks.h"
#include "block_io.h"
#include "computer_strategy.h"
#include "site_orders.h"

/* Block-form wrapper (retail 2.10) over the live computer site search, on the shared conversion in
   legacy_p3c_a11.c (every global by its DOS address). The search also reads the selection's hero far pointer
   ds:b2b6h and leader ds:b2e2h, the guardian strengths ds:2442h (12 words), the ally templates (six 24-byte army
   records at 307bh:0000h) and the observe word ds:d1c2h. A hero lost to the guardian redraws the board when
   observed: the tactical redraw 1a12:0214 and the marker settle 19d8:0056 are pinned and logged, made through the
   live search's show callback. */

W1SavedGame *w1b_load_ai_p3c11(W1ComputerContext **ai, uint32_t **rng);
void w1b_store_ai_p3c11(void);
int16_t w1b_word_p3c11(uint16_t offset);
W1Army *w1b_army_p3c11(uint16_t offset, uint16_t segment);

W1C_CALLEE_HOOK(uint16_t, w1c_redraw_view_p3c13, (void))
W1C_CALLEE_HOOK(void, w1c_settle_marker_p3c13, (void))

static void show_p3c13(void *view)
{
    (void)view;
    W1C_CALL(w1c_redraw_view_p3c13)();
    W1C_CALL(w1c_settle_marker_p3c13)();
}

/* 1d88:1803. The selected hero searches the unexplored site it stands on. The original's first ally target word
   is an uninitialized stack word; the live search starts from -1 (no city), as the game's march state does. */
int16_t w1b_search_ai_site(void)
{
    W1ComputerContext *ai;
    uint32_t *rng;
    W1SavedGame *g = w1b_load_ai_p3c11(&ai, &rng);
    W1Selection selection;
    W1BattleState war;
    W1SiteSearch search;
    int16_t result;

    memset(&selection, 0, sizeof selection);
    memset(&war, 0, sizeof war);
    selection.leader = w1b_army_p3c11((uint16_t)w1b_word_p3c11(W1C_ADDR(0xb2e2, 0xa56a)), (uint16_t)w1b_word_p3c11(W1C_ADDR(0xb2e4, 0xa56c)));
    war.edition = W1C_GAME_EDITION;
    war.game = g;
    war.selection = &selection;
    search.ai_cities = &ai->ai;
    search.guardian_strengths = (const int16_t *)w1_near_pointer(W1C_ADDR(0x2442, 0x1b3e));
    search.ally_templates = (const W1Army *)w1_dos_pointer(W1C_ADDR(0x307b, 0x2b4a), 0);
    search.hero = w1b_army_p3c11((uint16_t)w1b_word_p3c11(W1C_ADDR(0xb2b6, 0xa546)), (uint16_t)w1b_word_p3c11(W1C_ADDR(0xb2b8, 0xa548)));
    search.initial_ally_city = -1;
    result = w1_search_observed_ai_site(&war, &search, rng, w1b_word_p3c11(W1C_ADDR(0xd1c2, 0x17a6)) ? show_p3c13 : NULL, NULL);
    w1b_store_ai_p3c11();
    return result;
}
