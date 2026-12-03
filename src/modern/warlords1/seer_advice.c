#include "seer_advice.h"
#include "gameplay.h"
#include "player_search.h"
#include "warlords1.h"

int w1_visit_seer(W1PlayerOrders *orders, W1SeerAdvice *advice, int16_t site)
{
    W1SavedGame *game = orders->game;
    int16_t *used = site == 1 ? &game->seer_used : site == 7 ? &game->oracle_used : NULL;
    if (!orders->hero || site < 0 || site >= W1_RUIN_COUNT || game->inventory.sites[site].type != 2)
        return 0;
    advice->mode = W1_ADVICE_QUESTION;
    advice->gift = 0;
    if (used && !*used) {
        *used = 1;
        advice->gift = w1_dice(orders->rng, 3, 1000, 500);
        game->player_records[game->production.player].gold += advice->gift;
    }
    return 1;
}

static int list_advice(W1PlayerOrders *orders, W1SeerAdvice *advice, W1AdviceMode mode, int16_t query)
{
    if (advice->mode != W1_ADVICE_QUESTION) return 0;
    w1_build_object_list(&orders->game->inventory, query, 0, 0, NULL, 0, NULL);
    advice->mode = mode;
    advice->row = 0;
    return 1;
}

int w1_list_advice_items(W1PlayerOrders *orders, W1SeerAdvice *advice)
{
    return list_advice(orders, advice, W1_ADVICE_ITEMS, W1_ALL_ITEMS);
}

int w1_list_advice_sites(W1PlayerOrders *orders, W1SeerAdvice *advice)
{
    return list_advice(orders, advice, W1_ADVICE_SITES, W1_ALL_SITES);
}

static void w1_reveal_site(W1SavedGame *game, W1SeerAdvice *advice, int16_t id)
{
    const W1SiteRecord *site = &game->inventory.sites[id];
    advice->site = id;
    advice->contents = site->type;
    advice->guardian = site->guardian;
    if (site->guardian && site->x >= 0 && site->x < W1_MAP_WIDTH && site->y >= 0 && site->y < W1_MAP_HEIGHT &&
        (game->production.tiles[(unsigned)site->y * W1_MAP_WIDTH + site->x] & 0x8000u))
        advice->guardian = -1;
    if (site->type == 4 && site->item_index < W1_MAGIC_ITEMS) advice->item = site->item_index;
}

static void w1_locate_magic_item(W1SavedGame *game, W1SeerAdvice *advice, int16_t id)
{
    const W1ItemRecord *item = &game->inventory.items[id];
    const W1Production *world = &game->production;
    int16_t x = item->x, y = item->y, best = 10000;
    advice->location = item->location;
    advice->item = id;
    if (item->location == 2) {
        for (int i = 0; i < W1_RUIN_COUNT; ++i) {
            if (game->inventory.sites[i].item_index == id) {
                advice->site = (int16_t)i;
                break;
            }
        }
        return;
    }
    if (item->location == W1_ITEM_CARRIED) {
        if (item->carrier_slot < 0 || item->carrier_slot >= world->high_water) return;
        const W1Army *carrier = &world->armies[item->carrier_slot];
        x = carrier->x;
        y = carrier->y;
        advice->side = carrier->owner;
    } else if (item->location != W1_ITEM_ON_GROUND) {
        return;
    }
    /* The descending DOS scan keeps the higher-numbered city on a tie. */
    for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
        const W1ProductionCity *city = &world->cities[i];
        int16_t distance = w1_lords_distance(x, y, city->x, city->y);
        if (distance < best) {
            best = distance;
            advice->city = (int16_t)i;
        }
    }
    if (item->location == W1_ITEM_ON_GROUND && advice->city >= 0) {
        advice->side = world->cities[advice->city].owner;
        if (advice->side == 15) advice->side = 8;
    }
}

int w1_choose_advice(W1PlayerOrders *orders, W1SeerAdvice *advice)
{
    if ((advice->mode != W1_ADVICE_ITEMS && advice->mode != W1_ADVICE_SITES) ||
        advice->row < 0 || advice->row >= orders->game->inventory.list.count || !orders->hero)
        return 0;
    int16_t id = orders->game->inventory.list.ids[advice->row];
    if (id < 0 || id >= (advice->mode == W1_ADVICE_ITEMS ? W1_MAGIC_ITEMS : W1_RUIN_COUNT)) return 0;
    advice->item = advice->site = advice->city = advice->side = -1;
    advice->contents = advice->location = -1;
    advice->guardian = 0;
    if (advice->mode == W1_ADVICE_ITEMS)
        w1_locate_magic_item(orders->game, advice, id);
    else
        w1_reveal_site(orders->game, advice, id);
    advice->mode = W1_ADVICE_CLOSED;
    w1_spend_search_movement(&orders->selection, orders->hero, 4);
    if (orders->selection.group_active) orders->game->group_moves = orders->selection.group_moves;
    return 1;
}
