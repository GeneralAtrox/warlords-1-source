#include "hero_recruitment.h"
#include "army_cycle.h"
#include "battlefield.h"
#include "economy.h"
#include "site_orders.h"
#include <string.h>

const W1HeroSeam *w1_hero_seam;

int w1_read_hero_rules(FILE *file, W1HeroRules *rules)
{
    static const char magic[] = "W1HERO1";
    char header[sizeof magic];
    if (!file || fread(header, 1, sizeof header, file) != sizeof header ||
        memcmp(header, magic, sizeof magic)) return 0;
#define READ(f) if (fread(rules->f, 1, sizeof rules->f, file) != sizeof rules->f) return 0
    READ(names);
    READ(suffixes);
    READ(demo_computer_name);
    READ(movement_classes);
    READ(entourage_counts);
    READ(templates);
#undef READ
    for (int i = 0; i < 64; ++i)
        if (!memchr(rules->names[i], 0, sizeof rules->names[i])) return 0;
    for (int i = 0; i < 11; ++i)
        if (!memchr(rules->suffixes[i], 0, sizeof rules->suffixes[i])) return 0;
    return memchr(rules->demo_computer_name, 0, sizeof rules->demo_computer_name) != NULL;
}

void w1_suggest_hero_name(W1Edition edition, W1SavedGame *game, const W1HeroRules *rules,
                          char name[24], uint32_t *rng)
{
    if (edition == W1_DEMO_102) {
        int index = w1_dice(rng, 1, 62, -1);
        strcpy(name, rules->names[index]);
        return;
    }
    for (;;) {
        int index = w1_dice(rng, 1, 63, -1);
        for (int tries = 0; tries < 63; ++tries) {
            if (!game->used_names[index]) {
                strcpy(name, rules->names[index]);
                int suffix = game->name_suffix;
                if (suffix >= 0 && suffix <= 10) strcat(name, rules->suffixes[suffix]);
                return;
            }
            index = (index + 1) % 63;
        }
        memset(game->used_names, 0, 63);
        if (game->name_suffix < 10) ++game->name_suffix;
    }
}

int16_t w1_refresh_side_movement(W1Edition edition, W1SavedGame *game)
{
    W1Production *world = &game->production;
    for (int i = 0; i < world->high_water; ++i) {
        W1Army *army = &world->armies[i];
        if (army->owner != world->player || (edition == W1_RETAIL_210 && army->x == -1)) continue;
        army->flags &= 0xbfu;
        int carried = army->moves > 2 ? 2 : army->moves;
        army->moves = (int8_t)(carried + army->max_moves);
    }
    return 1;
}

void w1_settle_hero_hire(W1Edition edition, W1SavedGame *game, const W1HeroRules *rules,
                             W1HeroOffer *offer, const W1DemoHeroAI *ai, uint32_t *rng)
{
    W1Production *world = &game->production;
    const W1HeroSeam *seam = w1_hero_seam;
    int side = world->player;
    if (seam && seam->settling) seam->settling(seam->context);
    game->player_records[side].gold -= offer->price;
    ++game->inventory.hero_count;
    offer->price = 0;
    if (!offer->existing_hero) return;
    if (w1_dice(rng, 1, 100, 0) < 75) {
        int16_t type = w1_dice(rng, 1, 5, -1);
        int n = rules->entourage_counts[w1_dice(rng, 1, 7, -1)];
        if (seam && seam->entourage) seam->entourage(seam->context, (int16_t)n);
        for (int i = 0; i < n; ++i)
            w1_place_site_ally(world, rules->templates, type, offer->x, offer->y, rng);
    }
    if (game->diplomacy.human[side] == 0 && seam && seam->errand) {
        seam->errand(seam->context, offer->recruit);
    } else if (game->diplomacy.human[side] == 0 && ai) {
        W1StrategyMap map = *ai->map;
        map.army_count = world->high_water;
        W1DemoHeroAI orders = *ai;
        orders.map = &map;
        if (edition == W1_DEMO_102) w1_demo_assign_hero_errand(&orders, offer->recruit, rng);
        else w1_assign_hero_errand(&map, ai->exploration, offer->recruit, (uint8_t)side,
                                   game->difficulty[side], game->diplomacy.war_target[side],
                                   game->diplomacy.human, rng);
    }
}

void w1_create_named_hero(W1Edition edition, W1SavedGame *game, const W1HeroRules *rules,
                          W1HeroOffer *offer, const char *name, const W1DemoHeroAI *ai, uint32_t *rng)
{
    W1Production *world = &game->production;
    int side = world->player;
    int serial = 0;
    while (serial < 40 && game->inventory.hero_active[serial]) ++serial;
    if (serial == 40 || offer->city < 0 || offer->city >= W1_CITY_COUNT) return;
    int width = edition == W1_DEMO_102 ? 18 : 20;
    size_t length = strlen(name);
    if (length >= (size_t)width) return;
    memcpy(game->hero_name_bytes + serial * width, name, length + 1);
    game->inventory.hero_active[serial] = 1;
    if (strcmp(name, "SUPERVISOR") == 0) offer->supervisor = 1;
    W1ProductionCity *city = &world->cities[offer->city];
    for (int attempt = 0; attempt < 4; ++attempt) {
        int tile = game->diplomacy.human[side] == 1 || game->turn == 1 ? attempt : 3 - attempt;
        int16_t x = city->x + world->city_tile_dx[tile];
        int16_t y = city->y + world->city_tile_dy[tile];
        int16_t count;
        w1_find_army(world->armies, world->high_water, x, y, world->found_group, &count);
        if (count >= 8) continue;
        W1Army *unit = w1_allocate_army_slot(world->armies, &world->high_water, (int8_t)side);
        if (!unit) return;
        offer->recruit = unit;
        offer->x = unit->x = x;
        offer->y = unit->y = y;
        unit->type = 15;
        unit->moves = unit->max_moves = edition == W1_RETAIL_210 && game->turn != 1 ? 16 : 12;
        unit->strength = 5;
        unit->home_city = (int8_t)offer->city;
        unit->serial = (int16_t)serial;
        unit->hp = 1;
        unit->reserved14 = 0;
        unit->upkeep = 0;
        uint16_t *word = &world->tiles[y * W1_MAP_WIDTH + x];
        *word = (uint16_t)((*word & 0xf87fu) | (side << 7));
        w1_mark_army_tile_occupied(world->tiles, unit);
        if (w1_hero_seam && w1_hero_seam->placed) w1_hero_seam->placed(w1_hero_seam->context, offer);
        if (game->turn > 1) w1_settle_hero_hire(edition, game, rules, offer, ai, rng);
        break;
    }
}

int16_t w1_offer_hero(W1Edition edition, W1SavedGame *game, const W1HeroRules *rules,
                      W1HeroOffer *offer, const W1DemoHeroAI *ai, uint32_t *rng)
{
    W1Production *world = &game->production;
    int side = world->player;
    if (game->surrender_offered) return 0;
    int city_count = game->city_counts[side];
    int cap = city_count > 39 ? (city_count - 30) / 10 + 5 : 5;
    int own = 0, total = 0;
    for (int i = 0; i < world->high_water; ++i) {
        if (world->armies[i].type == 15) {
            ++total;
            if (world->armies[i].owner == side) ++own;
        }
    }
    offer->existing_hero = own != 0;
    if (total == 40 || own >= cap) return 0;
    int human = game->diplomacy.human[side] == 1;
    int difficulty = game->difficulty[side];
    if (game->turn == 1) offer->price = 0;
    else {
        int16_t sides = own ? 600 : 400;
        int16_t base = own ? 600 : 300;
        if (edition == W1_DEMO_102 && !human) {
            base /= 2;
            if (difficulty == 3) sides /= 2;
        }
        offer->price = w1_dice(rng, 1, sides, base);
    }
    int gold = game->player_records[side].gold;
    if (offer->price > gold) return 0;
    if (w1_dice(rng, 1, 30, 0) > 6 && game->turn != 1) return 0;
    int ordinal = w1_dice(rng, 1, (int16_t)city_count, 0);
    int best_city = -1;
    if (difficulty == 3 && !human && city_count > 30) {
        int best = 0;
        for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
            W1ProductionCity *c = &world->cities[i];
            if (c->owner != side || c->ai_target_city == -1) continue;
            int unit = c->preferred_units[1];
            if (edition == W1_RETAIL_210 && rules->movement_classes[unit] == 5) continue;
            int roll = w1_dice(rng, 1, 6, 0);
            if (roll > best) { best = roll; best_city = i; }
        }
    }
    if (best_city < 0) {
        for (int i = 0; i < W1_CITY_COUNT; ++i) {
            if (world->cities[i].owner != side) continue;
            best_city = i;
            if (--ordinal == 0) break;
        }
        /* On an exceptional one-past-end die roll, the demo's unbounded scan
         * continues into unrelated DOS data. Only real city records can be offered. */
        if (edition == W1_DEMO_102 && ordinal > 0) return 0;
    }
    if (best_city < 0) return 0;
    offer->city = (int16_t)best_city;
    const W1HeroSeam *seam = w1_hero_seam;
    if (human) {
        offer->decision = game->turn == 1 ? W1_HERO_NAME : W1_HERO_HIRE;
        if (seam && seam->present) seam->present(seam->context, offer);
        if (offer->decision == W1_HERO_NAME) {
            ++game->inventory.hero_count;
            if (seam && seam->name_recruit) seam->name_recruit(seam->context, human, rng);
            else w1_suggest_hero_name(edition, game, rules, offer->name, rng);
        }
    } else if (game->turn == 1 || (int16_t)(offer->price + 300) < gold) {
        if (seam && seam->name_recruit) seam->name_recruit(seam->context, human, rng);
        else {
            if (edition == W1_RETAIL_210) w1_suggest_hero_name(edition, game, rules, offer->name, rng);
            else strcpy(offer->name, rules->demo_computer_name);
            w1_create_named_hero(edition, game, rules, offer, offer->name, ai, rng);
        }
    }
    return 1;
}

int w1_handle_hero_input(W1Edition edition, W1SavedGame *game, const W1HeroRules *rules,
                         W1HeroOffer *offer, enum W1HeroInput input, const char *name, uint32_t *rng)
{
    if (input == W1_CONFIRM_HERO_NAME) {
        size_t width = edition == W1_DEMO_102 ? 18u : 20u;
        if (offer->decision != W1_HERO_NAME || !name || strlen(name) >= width) return 0;
        w1_create_named_hero(edition, game, rules, offer, name, NULL, rng);
    } else {
        if (offer->decision != W1_HERO_HIRE) return 0;
        if (input == W1_ACCEPT_HIRE) {
            offer->decision = W1_HERO_NAME;
            w1_suggest_hero_name(edition, game, rules, offer->name, rng);
            return 1;
        }
        if (input != W1_DECLINE_HIRE) return 0;
    }
    offer->decision = W1_HERO_NONE;
    game->player_records[game->production.player].reserved10[0] = 1;
    return 1;
}

int w1_begin_side_turn(W1Edition edition, W1SavedGame *game, const W1HeroRules *rules,
                       W1HeroOffer *offer, int16_t side, const W1DemoHeroAI *ai, uint32_t *rng)
{
    if (side < 0 || side >= 8) return 0;
    if (game->diplomacy.human[side] != 1 && game->city_counts[side] < 1) return 0;
    W1Production *world = &game->production;
    world->player = side;
    game->selected_army_offset = 0;
    if (edition == W1_RETAIL_210 && game->diplomacy.human[side] == 1) {
        W1SavedPlayer *player = &game->player_records[side];
        for (int i = W1_CITY_COUNT - 1; i >= 0; --i) {
            W1ProductionCity *city = &world->cities[i];
            if (city->x == player->capital_x && city->y == player->capital_y) {
                if (city->owner != side) w1_relocate_captured_capital(game, side);
                break;
            }
        }
    }
    w1_refresh_side_movement(edition, game);
    w1_rebuild_army_occupancy(world->tiles, world->armies, world->high_water);
    if (game->diplomacy.human[side] == 1) {
        W1SavedPlayer *p = &game->player_records[side];
        w1_begin_group_cycle(world);
        game->view.x = p->capital_x;
        game->view.y = p->capital_y;
        game->view.left = p->capital_x - 4;
        game->view.right = p->capital_x + 4;
        game->view.top = p->capital_y - 4;
        game->view.bottom = p->capital_y + 3;
    }
    w1_settle_turn_treasury(game, NULL, NULL);
    if (!w1_offer_hero(edition, game, rules, offer, ai, rng) && game->diplomacy.human[side] == 1)
        game->player_records[side].reserved10[0] = 1;
    return 1;
}

int w1_begin_first_turn(W1Edition edition, W1SavedGame *game, const W1HeroRules *rules,
                        W1HeroOffer *offer, int16_t side, uint32_t *rng)
{
    if (game->turn != 1 || side < 0 || side >= 8 || game->city_counts[side] < 1) return 0;
    return w1_begin_side_turn(edition, game, rules, offer, side, NULL, rng);
}
