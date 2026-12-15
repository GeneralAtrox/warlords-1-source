/* Headless adapter for tools/lockstep_match.py. Keep the live core's pointer-rich
 * types on the C side. One process owns one match, including the AI's memory. */
#include "city_reinforcements.h"
#include "palette.h"
#include "scenario.h"
#include "warlords1.h"

static W1SavedGame game;
static W1Army armies[W1_ARMY_SLOTS];
static uint16_t tiles[W1_MAP_WIDTH * W1_MAP_HEIGHT];
static uint32_t rng;
static W1HeroRules heroes;
static W1PlayerRules player;
static W1ComputerRules computer;
static W1MarchRules march;
static W1CityStrategyRules city;
static W1OffensiveRules offensive;
static W1TurnController turns;
static W1ComputerContext ai;
static W1MarchState state;
static W1CityPlanning plan;
static W1Reinforcements supply;

/* Retail addresses from the save/load transfers (compare_saves.mirror).
 * Include the whole arrays, even fields and unused slots omitted by fwrite. */
typedef struct {
    const char *name;
    const void *data;
    size_t size;
    int segment_slot, offset;
} MatchField;

#define FIELD(member, off) {#member, &game.member, sizeof(game.member), 0, off}
static const MatchField fields[] = {
    FIELD(turn, 0xb6d4), FIELD(production.player, 0x7ea6),
    FIELD(production.cities, 0x4632), {"armies", armies, sizeof armies, 0x92b4, 0},
    {"map", tiles, sizeof tiles, 0x92b6, 0x42}, FIELD(player_records, 0x20de),
    FIELD(inventory.items, 0x217e), FIELD(inventory.sites, 0x7ec6),
    FIELD(production.high_water, 0xacc8), FIELD(production.serials, 0x6cc0),
    FIELD(production.upkeep, 0x20be), FIELD(income, 0x20ce), FIELD(city_counts, 0x20ae),
    FIELD(alive, 0x2322), FIELD(selected_army_offset, 0xb2e2), FIELD(saved_word_aa60, 0xaa60),
    FIELD(group_moves, 0xb716), FIELD(group_costs, 0xcfa8), FIELD(group_count, 0xad5e),
    FIELD(hero_name_bytes, 0xcc88), FIELD(inventory.hero_active, 0x65be),
    FIELD(inventory.hero_count, 0xb8c4), FIELD(view.top, 0xad60), FIELD(view.left, 0xb712),
    FIELD(view.bottom, 0xd1ca), FIELD(view.right, 0xb6f6), FIELD(view.x, 0xaf00), FIELD(view.y, 0xaf04),
    FIELD(diplomacy.human, 0x7e86), FIELD(saved_word_7ea8, 0x7ea8), FIELD(diplomacy.hostility, 0xb804),
    FIELD(diplomacy.war_target, 0xcc74), FIELD(seer_used, 0x2478), FIELD(oracle_used, 0x247a),
    FIELD(surrender_offered, 0x2474), FIELD(difficulty, 0x7e96), FIELD(war_over, 0x2476),
    FIELD(observe, 0x208e), FIELD(enhance, 0x209e), FIELD(used_names, 0xb32e),
    FIELD(name_suffix, 0xae24), FIELD(intense_combat, 0x2088),
    {"ms_rand", &rng, sizeof rng, 0, 0x8fa2}, {0}
};

const MatchField *w1_lockstep_open(const char *tables, const char *map, uint16_t seed, int level, int humans)
{
    W1Edition edition;
    W1ScenarioSetup setup = {0};
    W1PaletteTables palettes;
    FILE *file = fopen(tables, "rb");
    if (!file) return NULL;
    game.production.armies = armies;
    game.production.tiles = tiles;
    int ok = w1_read_scenario_tables(file, &edition, &game, &setup) && edition == W1_RETAIL_210 &&
             w1_read_hero_rules(file, &heroes) && w1_read_palette_tables(file, &palettes) &&
             w1_read_player_rules(file, &player) && w1_read_computer_rules(file, &computer) == 1 &&
             w1_read_march_rules(file, &march) == 1 && march.have_opening == 1 &&
             w1_read_city_strategy_rules(file, &city) == 1 && w1_read_offensive_rules(file, &offensive) == 1;
    fclose(file);
    if (!ok) return NULL;
    file = fopen(map, "rb");
    if (!file) return NULL;
    ok = w1_load_illuria_map(file, tiles);
    fclose(file);
    if (!ok) return NULL;
    for (int i = 0; i < 8; ++i) {
        game.diplomacy.human[i] = (int16_t)(i < humans);
        game.difficulty[i] = (int16_t)level;
    }
    /* w1new's generator, before the first side opens. Saves omit the RNG. */
    w1_ms_srand(&rng, seed);
    w1_start_new_game(edition, &game, &setup, &rng);
    w1_open_turns(&turns, edition, &game, &heroes, &rng);
    w1_open_computer_context(&ai, &computer, &player);
    state.observe_all = 1;
    state.initial_ally_city = state.last_followup_city = state.march.last_city = -1;
    return fields;
}

/* The same phase calls as board_computer.c, with no presentation callbacks. */
int w1_lockstep_advance(int first)
{
    const W1DemoOrderMemory memory = {NULL, NULL, W1_ARMY_SLOTS};
    if (first) w1_start_first_round(&turns);
    else if (turns.phase == W1_TURN_HUMAN) w1_end_human_turn(&turns);
    else if (turns.phase == W1_TURN_COMPUTER) {
        w1_march_computer_armies(&turns, &ai, &computer, &player, &state, &march, &memory);
        if (turns.phase == W1_TURN_COMPUTER_CITIES)
            w1_plan_computer_expansion(&turns, &ai, &computer, &player, &city, &plan);
        if (turns.phase == W1_TURN_COMPUTER_CITY_ORDERS)
            w1_review_city_orders(&turns, &ai, &computer, &city, &offensive, &plan);
        if (turns.phase == W1_TURN_COMPUTER_OFFENSIVES)
            w1_issue_computer_production(&turns, &ai, &city, &plan, &supply);
        if (turns.phase == W1_TURN_COMPUTER_SPECIAL_ORDERS)
            w1_complete_computer_marches(&turns, &ai, &computer, &player, &state, &march, &supply, &memory);
    }
    if (turns.phase == W1_TURN_HERO) {
        if (turns.offer.decision == W1_HERO_NAME)
            w1_turn_hero_input(&turns, W1_CONFIRM_HERO_NAME, turns.offer.name);
        else w1_turn_hero_input(&turns, W1_DECLINE_HIRE, NULL);
    }
    return turns.phase;
}
