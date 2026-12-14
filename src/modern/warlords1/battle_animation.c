#include "battle_animation.h"

W1BattlePoint w1_battle_formation_point(int attacking, int count, int index)
{
    int row = index / 8;
    int column = index % 8;
    int row_count = count - row * 8;
    if (row_count > 8) row_count = 8;
    W1BattlePoint point;
    point.attacking = attacking != 0;
    point.index = (uint8_t)index;
    point.x = (int16_t)(132 - 16 * row_count + 32 * column);
    point.y = (int16_t)(attacking ? 69 : 3 + 15 * row);
    return point;
}

void w1_draw_battle_formations(int attackers, int defenders, int neutral,
                               void (*icon)(void *context, W1BattlePoint point, int generic),
                               void *context)
{
    for (int i = 0; i < defenders; ++i)
        icon(context, w1_battle_formation_point(0, defenders, i), neutral);
    for (int i = 0; i < attackers; ++i)
        icon(context, w1_battle_formation_point(1, attackers, i), 0);
}

void w1_animate_battle_casualties(const W1BattleReport *report, int attackers, int defenders,
                                 int neutral_result, int sound, const W1BattleAnimation *animation,
                                 void *context)
{
    if (neutral_result >= 0) {
        int attacking = !neutral_result;
        int count = attacking ? attackers : defenders;
        for (int i = 0; i < count; ++i) {
            if (sound) animation->sound(context);
            else animation->wait(context, 3);
            animation->flash(context, w1_battle_formation_point(attacking, count, i));
            animation->wait(context, 3);
        }
        return;
    }
    int next[2] = {0, 0};
    for (int i = 0; i < report->casualty_count; ++i) {
        int attacking = report->casualty_order[i] == 1;
        int count = attacking ? attackers : defenders;
        animation->sound(context);
        animation->flash(context, w1_battle_formation_point(attacking, count, next[attacking]++));
        animation->wait(context, 3);
        animation->wait(context, 10);
    }
}
