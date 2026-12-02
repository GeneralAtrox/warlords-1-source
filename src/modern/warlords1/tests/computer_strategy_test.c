#include "computer_strategy.h"
#include "army_dispatch.h"
#include "scenario_extensions.h"
#include <string.h>

static W1ComputerRules rules;
static W1ComputerContext context;
static W1SavedGame game;
static W1Army armies[3];
static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];
static W1PlayerRules player_rules;
static W1HeroRules heroes;
static W1MarchRules march_rules;
static W1MarchState marching;

static int hero_marches(W1Edition edition)
{
    memset(&game,0,sizeof game);
    memset(armies,0,sizeof armies);
    memset(&marching,0,sizeof marching);
    game.production.armies = armies;
    game.production.tiles = tiles;
    game.production.high_water = 1;
    W1Army *hero = &armies[0];
    hero->x = game.inventory.sites[9].x = 45;
    hero->y = game.inventory.sites[9].y = 60;
    game.inventory.sites[9].type = 2;
    hero->owner = 0;
    hero->type = 15;
    hero->moves = 12;
    hero->strength = 8;
    hero->destination_x = 109;
    hero->destination_y = -1;
    uint32_t rng = 7;
    w1_open_computer_context(&context,&rules,&player_rules);
    if (w1_run_ai_marches(edition,&game,&heroes,march_rules.guardian_strength,&context,
                          &rules,&player_rules,&marching,NULL,&rng) != 1) return 0;
    return game.player_records[0].gold >= 803 && hero->destination_x == -1 &&
           !game.selected_army_offset && !marching.march.selected.leader;
}

static int read_extensions(void)
{
    static const unsigned char mixed[] = "W1REPORT\x03\0abcW1AIDATA\x02\0xy";
    char out[3];
    FILE *f = tmpfile();
    if (!f) return 0;
    fwrite(mixed, 1, sizeof mixed-1, f);
    rewind(f);
    int ok = w1_read_scenario_extension(f, "W1AIDATA", out, 2) == 1 && !memcmp(out,"xy",2) &&
             w1_read_scenario_extension(f, "W1REPORT", out, 3) == 1 && !memcmp(out,"abc",3) &&
             !w1_read_scenario_extension(f, "W1ABSENT", out, 2) &&
             w1_read_scenario_extension(f, "W1AIDATA", out, 3) == -1 && ftell(f) == 0;
    fseek(f, 0, SEEK_END);
    fwrite("W1BROKEN", 1, 8, f);
    rewind(f);
    ok = ok && w1_read_scenario_extension(f, "W1ABSENT", out, 2) == -1;
    fclose(f);
    return ok;
}

int main(void)
{
    if (!read_extensions()) return 1;
    for (int edition = 0; edition < 2; ++edition) {
        memset(&game, 0, sizeof game);
        memset(armies, 0, sizeof armies);
        game.production.armies = armies;
        game.production.high_water = 3;
        game.production.player = 1;
        game.diplomacy.war_target[1] = 2;
        game.diplomacy.war_target[2] = 1;
        game.diplomacy.human[0] = 1;
        game.difficulty[1] = game.difficulty[2] = 3;
        game.alive[0] = game.alive[1] = game.alive[2] = 1;
        game.city_counts[0] = 30;
        game.city_counts[1] = game.city_counts[2] = 15;
        game.production.cities[4].owner = 2;
        for (int i = 0; i < 3; ++i) {
            armies[i].owner = 1;
            armies[i].type = i ? 15 : 0;
            armies[i].upkeep = 2;
            armies[i].destination_x = 4;
            armies[i].destination_y = 7;
        }
        uint32_t seed = 1;
        int answer = w1_prepare_ai_strategy((W1Edition)edition, &game, &context, &rules, NULL, &seed);
        if (!answer || game.diplomacy.war_target[1] != -1 || game.diplomacy.war_target[2] != -1) return 2;
        if (edition == W1_DEMO_102) {
            if (armies[0].owner != -1 || armies[1].destination_x != -1 || game.production.upkeep[1] != -2)
                return 3;
        } else if (armies[0].destination_x != 7 || game.diplomacy.hostility[1][0] != 10) return 4;
        if (!hero_marches((W1Edition)edition)) return 5;
    }
    return 0;
}
