#include "seer_board.h"
#include <stdio.h>

void w1_show_advice_choices(const W1Inventory *inventory, const W1SeerAdvice *advice,
                            char message[79], const char **first, const char **second, const char **third)
{
    if (advice->mode == W1_ADVICE_QUESTION) {
        if (advice->gift)
            snprintf(message, 79, "Your hero received %d gold. Ask about an item or a site.", advice->gift);
        else
            snprintf(message, 79, "Ask about an item or a site.");
        *first = "Items (I)";
        *second = "Sites (S)";
        *third = "Leave (X)";
    } else {
        const W1ObjectList *list = &inventory->list;
        snprintf(message, 79, "%s %d of %d: %.20s", advice->mode == W1_ADVICE_ITEMS ? "Item" : "Site",
                 advice->row + 1, list->count, list->names[advice->row]);
        *first = "Previous ([)";
        *second = "Next (])";
        *third = "Ask (Enter)    Leave (X)";
    }
}

static void describe_advice(const W1SavedGame *game, const W1SeerAdvice *advice,
                            const W1AdviceNames *names, char message[79])
{
    static const char *const contents[] = {"Empty", "Library", "Seer or Oracle", "Temple", "Artifact",
                                           "Altar", "Throne", "Gold", "Allies"};
    const W1Inventory *inventory = &game->inventory;
    if (advice->contents >= 0) {
        char guard[30];
        if (!advice->guardian) snprintf(guard, sizeof guard, "Unguarded");
        else if (advice->guardian < 0) snprintf(guard, sizeof guard, "Already explored");
        else if (advice->guardian < 12 && names->guardians[advice->guardian][0])
            snprintf(guard, sizeof guard, "Guardian: %.15s", names->guardians[advice->guardian]);
        else snprintf(guard, sizeof guard, "Guardian %d", advice->guardian);
        snprintf(message,79,"%s. %s%s%.20s.", guard, advice->contents < 9 ? contents[advice->contents] : "Unknown",
                 advice->item >= 0 ? ": " : "", advice->item >= 0 ? inventory->items[advice->item].name : "");
    } else {
        const char *item = inventory->items[advice->item].name;
        if (advice->site >= 0) {
            snprintf(message,79,"%.20s is at %.20s.", item, inventory->sites[advice->site].name);
        } else if (advice->city >= 0) {
            char side[21];
            if (advice->side >= 0 && advice->side < 9 && names->factions[advice->side][0])
                snprintf(side,sizeof side,"%.19s",names->factions[advice->side]);
            else snprintf(side,sizeof side,"Side %d",advice->side);
            snprintf(message,79,advice->location == W1_ITEM_CARRIED ? "%.20s: %.19s hero near %.20s."
                                                                   : "%.20s: near %.19s city %.20s.",
                     item,side,game->production.cities[advice->city].name);
        } else {
            snprintf(message,79,"%.20s: no location given.",item);
        }
    }
}

int w1_handle_advice_key(W1PlayerOrders *orders, W1SeerAdvice *advice, unsigned key,
                         const W1AdviceNames *names, char message[79])
{
    if (key == 27 || key == 'x' || key == 'X') {
        advice->mode = W1_ADVICE_CLOSED;
        message[0] = 0;
        return 1;
    }
    if (advice->mode == W1_ADVICE_QUESTION) {
        if (key == 'i' || key == 'I') return w1_list_advice_items(orders, advice);
        if (key == 's' || key == 'S') return w1_list_advice_sites(orders, advice);
        return 0;
    }
    if (key == '[') {
        if (advice->row > 0) --advice->row;
    } else if (key == ']') {
        if (advice->row + 1 < orders->game->inventory.list.count) ++advice->row;
    } else if (key == 13 && w1_choose_advice(orders, advice)) {
        describe_advice(orders->game, advice, names, message);
    } else return 0;
    return 1;
}

unsigned w1_advice_click(W1AdviceMode mode, int x, int y)
{
    if (y < 188 || y >= 199) return 0;
    if (x >= 8 && x < 144) return mode == W1_ADVICE_QUESTION ? 'i' : '[';
    if (x >= 160 && x < 296) return mode == W1_ADVICE_QUESTION ? 's' : ']';
    if (x >= 320 && x < 432) return mode == W1_ADVICE_QUESTION ? 'x' : 13;
    if (mode != W1_ADVICE_QUESTION && x >= 440 && x < 544) return 'x';
    return 0;
}
