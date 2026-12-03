#include "ruin_encounter.h"
#include "player_search.h"
#include "site_orders.h"
#include "warlords1.h"

enum W1RuinOutcome w1_enter_hero_ruin(W1PlayerOrders *orders, int16_t index,
                                     const int16_t guardian_strengths[12],
                                     const W1Army ally_templates[6], W1RuinEncounter *encounter)
{
    W1SavedGame *game = orders->game;
    W1Production *world = &game->production;
    W1Army *hero = orders->hero;
    encounter->outcome = W1_RUIN_UNAVAILABLE;
    encounter->site = index;
    encounter->amount = encounter->guardian = 0;
    if (!hero || !orders->selection.leader || (unsigned)index >= W1_RUIN_COUNT) return encounter->outcome;
    W1SiteRecord *site = &game->inventory.sites[index];
    int kind = site->type;
    if ((kind != 0 && (kind < 4 || kind > 8)) || (unsigned)site->x >= W1_MAP_WIDTH ||
        (unsigned)site->y >= W1_MAP_HEIGHT || hero->x != site->x || hero->y != site->y)
        return encounter->outcome;
    uint16_t *tile = &world->tiles[(long)site->y * W1_MAP_WIDTH + site->x];
    if ((*tile & 0x8000u) || (kind == 4 && site->item_index >= W1_MAGIC_ITEMS) ||
        (kind == 8 && (!ally_templates || site->guardian < 5 || site->guardian > 10)) ||
        (kind != 8 && site->guardian && (!guardian_strengths || site->guardian >= 12)))
        return encounter->outcome;
    w1_spend_search_movement(&orders->selection, hero, 20);
    if (orders->selection.group_active) game->group_moves = orders->selection.group_moves;
    encounter->guardian = site->guardian;
    if (kind != 8 && site->guardian) {
        W1BattleState battle = {0};
        W1SiteSearch search = {0};
        battle.edition = orders->edition;
        battle.game = game;
        search.hero = hero;
        search.guardian_strengths = guardian_strengths;
        if (w1_guardian_kills_hero(&battle, &search, site, orders->rng)) {
            w1_drop_fallen_hero_items(&game->inventory,world->armies,world->high_water,hero,hero->x,hero->y);
            w1_release_army_slot(hero,world->upkeep);
            if (orders->edition == W1_RETAIL_210)
                w1_rebuild_army_occupancy(world->tiles,world->armies,world->high_water);
            w1_deselect_player_army(orders);
            w1_center_viewport(&game->view);
            return encounter->outcome = W1_RUIN_HERO_SLAIN;
        }
        w1_center_viewport(&game->view);
        site->guardian = 0;
    }
    switch (kind) {
    case 4: {
        W1ItemRecord *item = &game->inventory.items[site->item_index];
        item->location = W1_ITEM_ON_GROUND;
        item->carrier_slot = 0;
        item->x = hero->x;
        item->y = hero->y;
        site->type = 0;
        encounter->amount = site->item_index;
        encounter->outcome = W1_RUIN_ARTIFACT;
        break;
    }
    case 5: return encounter->outcome = W1_RUIN_ALTAR;
    case 6: return encounter->outcome = W1_RUIN_THRONE;
    case 7:
        encounter->amount = w1_dice(orders->rng,3,1000,500);
        game->player_records[world->player].gold += encounter->amount;
        encounter->outcome = W1_RUIN_GOLD;
        break;
    case 8: {
        int count = w1_dice(orders->rng,1,3,0) == 3 ? 2 : 1;
        for (int i = 0; i < count; ++i)
            if (w1_place_site_ally(world,ally_templates,(int16_t)(site->guardian-5),hero->x,hero->y,orders->rng))
                ++encounter->amount;
        encounter->outcome = W1_RUIN_ALLIES;
        break;
    }
    default: return encounter->outcome = W1_RUIN_EMPTY;
    }
    *tile |= 0x8000u;
    w1_deselect_player_army(orders);
    w1_center_viewport(&game->view);
    return encounter->outcome;
}

static int16_t w1_pray_at_altar(W1PlayerOrders *orders)
{
    int16_t gain = w1_dice(orders->rng,1,2,-1) && orders->hero->strength < 9 ? 1 : 0;
    orders->hero->strength += (int8_t)gain;
    return gain;
}

static int16_t w1_sit_on_throne(W1PlayerOrders *orders)
{
    W1Army *hero = orders->hero;
    int16_t change = orders->edition == W1_RETAIL_210 ?
        (w1_dice(orders->rng,1,100,0) < 80 ? 1 : -1) :
        (w1_dice(orders->rng,1,2,-1) ? 1 : -1);
    if ((hero->strength == 9 && change > 0) || (!hero->strength && change < 0)) return 0;
    hero->strength += (int8_t)change;
    return change;
}

enum W1RuinOutcome w1_answer_hero_ruin(W1PlayerOrders *orders,W1RuinEncounter *encounter,int accept)
{
    if (encounter->outcome != W1_RUIN_ALTAR && encounter->outcome != W1_RUIN_THRONE)
        return encounter->outcome;
    W1Army *hero = orders->hero;
    if (!hero) return W1_RUIN_UNAVAILABLE;
    if (accept) {
        encounter->amount = encounter->outcome == W1_RUIN_ALTAR ?
            w1_pray_at_altar(orders) : w1_sit_on_throne(orders);
        orders->game->production.tiles[(long)hero->y * W1_MAP_WIDTH + hero->x] |= 0x8000u;
        encounter->outcome = W1_RUIN_STRENGTH;
    } else encounter->outcome = W1_RUIN_LEFT;
    w1_deselect_player_army(orders);
    return encounter->outcome;
}
