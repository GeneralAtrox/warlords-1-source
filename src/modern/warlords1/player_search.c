#include "player_search.h"
#include "scenario_extensions.h"
#include <string.h>

static int16_t moves_after_search(int16_t moves, int16_t cost)
{
    return moves > cost ? moves - cost : 0;
}

void w1_spend_search_movement(W1Selection *selection, W1Army *hero, int16_t cost)
{
    if (hero) {
        hero->moves = (int8_t)moves_after_search(hero->moves, cost);
        if (selection->group_active && selection->group_moves > hero->moves)
            selection->group_moves = hero->moves;
    } else if (selection->group_active) {
        selection->group_moves = moves_after_search(selection->group_moves, cost);
        for (int i = 0; i < 8; ++i) {
            W1Army *unit = selection->slot[i];
            if (unit) unit->moves = (int8_t)moves_after_search(unit->moves, cost);
        }
    } else if (selection->leader) {
        selection->leader->moves = (int8_t)moves_after_search(selection->leader->moves, cost);
    }
}

int16_t w1_bless_selected_armies(W1Selection *selection, int16_t site)
{
    /* Each of Illuria's four temples grants a separate, permanent blessing. */
    static const uint8_t blessing[] = {2, 0, 4, 0, 0, 8, 16};
    uint8_t flag = site >= 0 && site < 7 ? blessing[site] : 0;
    int16_t blessed = 0;
    int count = selection->group_active ? 8 : 1;
    for (int i = 0; i < count; ++i) {
        W1Army *unit = selection->group_active ? selection->slot[i] : selection->leader;
        if (!unit) continue;
        if (flag && !(unit->flags & flag)) {
            unit->flags |= flag;
            ++unit->strength;
            ++blessed;
        }
        if (unit->strength > 9) unit->strength = 9;
    }
    return blessed;
}

W1SearchResult w1_search_player_tile(W1PlayerOrders *orders, W1PlayerSearch *result)
{
    W1Army *leader = orders->selection.leader;
    W1SavedGame *game = orders->game;
    W1Inventory *inventory = &game->inventory;
    result->site = -1;
    result->newly_blessed = 0;
    if (!leader) return W1_SEARCH_NO_ARMY;
    if (leader->moves < 1) return W1_SEARCH_EXHAUSTED;
    int x = leader->x, y = leader->y;
    if (x < 0 || x >= W1_MAP_WIDTH || y < 0 || y >= W1_MAP_HEIGHT) return W1_SEARCH_NO_ARMY;
    uint16_t tile = game->production.tiles[(unsigned)y * W1_MAP_WIDTH + x];
    if (orders->rules->terrain[tile & 127] == 11) {
        for (int i = 0; i < W1_RUIN_COUNT; ++i) {
            const W1SiteRecord *site = &inventory->sites[i];
            if (site->x != x || site->y != y) continue;
            result->site = (int16_t)i;
            if (site->type == 3) {
                result->newly_blessed = w1_bless_selected_armies(&orders->selection, (int16_t)i);
                return W1_SEARCH_TEMPLE;
            }
            if (orders->hero && !(tile & 0x8000)) return W1_SEARCH_HERO_ENCOUNTER;
            break;
        }
    }
    w1_build_object_list(inventory, W1_GROUND_ITEMS, (int16_t)x, (int16_t)y,
                         game->production.armies, game->production.high_water, NULL);
    w1_spend_search_movement(&orders->selection, (tile & 0x8000) ? NULL : orders->hero, 4);
    if (orders->selection.group_active) game->group_moves = orders->selection.group_moves;
    return W1_SEARCH_GROUND;
}

int w1_read_library_text(FILE *file, W1LibraryText *text)
{
    int found = w1_read_scenario_extension(file, "W1LIBTXT", text, sizeof *text);
    if (found != 1) return found;
    for (int i = 0; i < 2; ++i) if (!memchr(text->intro[i], 0, sizeof text->intro[i])) return -1;
    for (int i = 0; i < 6; ++i) if (!memchr(text->messages[i], 0, sizeof text->messages[i])) return -1;
    for (int i = 0; i < 12; ++i) if (!memchr(text->sayings[i], 0, sizeof text->sayings[i])) return -1;
    for (int i = 0; i < 8; ++i) if (!memchr(text->regions[i], 0, sizeof text->regions[i])) return -1;
    for (int i = 0; i < 10; ++i) if (!memchr(text->guardians[i], 0, sizeof text->guardians[i])) return -1;
    if (!memchr(text->following_site_name, 0, sizeof text->following_site_name) ||
        !memchr(text->following_guardian, 0, sizeof text->following_guardian)) return -1;
    return 1;
}

/* The game's templates contain up to two %s fields. DOS save names can occupy
 * all twenty bytes without a terminator. Read those names within their records. */
static void library_message(char output[96], const char *format, const char *first, const char *second)
{
    unsigned used = 0;
    while (*format && used < 95) {
        if (format[0] == '%' && format[1] == 's') {
            for (unsigned i = 0; i < 20 && first[i] && used < 95; ++i) output[used++] = first[i];
            first = second;
            second = "";
            format += 2;
        } else {
            output[used++] = *format++;
        }
    }
    output[used] = 0;
}

int w1_search_library(W1PlayerOrders *orders, const W1LibraryText *text, char message[96])
{
    int16_t clue[2];
    return w1_search_library_clue(orders, text, message, clue);
}

int w1_search_library_clue(W1PlayerOrders *orders, const W1LibraryText *text, char message[96], int16_t clue[2])
{
    W1SavedGame *game = orders->game;
    W1Inventory *inventory = &game->inventory;
    message[0] = 0;
    int category = w1_dice(orders->rng, 1, 3, 0);
    clue[0] = (int16_t)category;
    clue[1] = -1;
    switch (category) {
    case 1: {
        int saying = w1_dice(orders->rng, 1, 12, -1);
        clue[1] = (int16_t)saying;
        if (saying < 12) strcpy(message, text->sayings[saying]);
        else {
            /* The word after the twelve pointers is 0x6564 in both games.
             * It points into different live records in the two data segments. */
            const char *bytes;
            size_t available;
            if (orders->edition == W1_DEMO_102) {
                bytes = (const char *)game->production.serials + (0x6564 - 0x612a);
                available = sizeof game->production.serials - (0x6564 - 0x612a);
            } else {
                bytes = (const char *)game->production.cities + (0x6564 - 0x4632);
                available = sizeof game->production.cities - (0x6564 - 0x4632);
            }
            size_t length = 0;
            while (length < available && length < 95 && bytes[length]) ++length;
            memcpy(message, bytes, length);
            message[length] = 0;
        }
        break;
    }
    case 2: {
        int index = w1_dice(orders->rng, 1, W1_MAGIC_ITEMS, -1);
        clue[1] = (int16_t)index;
        if (index == W1_MAGIC_ITEMS) {
            /* The adjacent record starts at the eight side-alive words. Its
             * location and site fields overlap two rules whose values are 2. */
            char adjacent_name[sizeof game->alive + 1] = {0};
            memcpy(adjacent_name, game->alive, sizeof game->alive);
            library_message(message, text->messages[2], adjacent_name, inventory->sites[2].name);
            break;
        }
        const W1ItemRecord *item = &inventory->items[index];
        const char *place = "";
        if (item->location == W1_ITEM_ON_GROUND) {
            /* Both DOS executables use the viewport focus, even when the item is elsewhere. */
            int region = (game->view.y * 2 / W1_MAP_HEIGHT) * 4 + game->view.x * 4 / W1_MAP_WIDTH;
            if (region >= 0 && region < 8) place = text->regions[region];
        } else if (item->location == 2 && item->carrier_slot >= 0 && item->carrier_slot < W1_RUIN_COUNT) {
            place = inventory->sites[item->carrier_slot].name;
        }
        if (item->location <= W1_ITEM_CARRIED)
            library_message(message, text->messages[item->location], item->name, place);
        break;
    }
    case 3: {
        int index = w1_dice(orders->rng, 1, 32, 7);
        clue[1] = (int16_t)index;
        if (index == W1_RUIN_COUNT) {
            library_message(message, text->messages[4], text->following_guardian, text->following_site_name);
            break;
        }
        const W1SiteRecord *site = &inventory->sites[index];
        if (site->guardian && site->guardian < 10)
            library_message(message, text->messages[4], text->guardians[site->guardian], site->name);
        else
            library_message(message, text->messages[5], site->name, "");
        break;
    }
    }
    w1_spend_search_movement(&orders->selection, orders->hero, 4);
    if (orders->selection.group_active) game->group_moves = orders->selection.group_moves;
    return category <= 3;
}
