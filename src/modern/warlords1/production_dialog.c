#include "production_dialog.h"
#include <string.h>

static void remember_report_display(void *context, enum W1ReportAction action, int16_t city,
                                    int16_t marker, const char *message)
{
    W1HumanProduction *dialog = context;
    (void)message; /* The report already wrote its formatted text into dialog->message. */
    if (action == W1_REDRAW_MAP) {
        dialog->map_mark_count = 0;
    } else if (action == W1_MARK_CITY && dialog->map_mark_count < 2) {
        unsigned i = dialog->map_mark_count++;
        dialog->map_cities[i] = city;
        dialog->map_markers[i] = (uint8_t)marker;
    } else if (action == W1_SHOW_PRODUCTION_MESSAGE) {
        dialog->notice = 1;
    }
}

int w1_open_production_dialog(W1HumanProduction *dialog, const W1ProductionText *text)
{
    memset(dialog, 0, sizeof *dialog);
    for (int i = 0; i < 16; ++i) {
        if (!memchr(text->units[i], 0, sizeof text->units[i])) return 0;
        dialog->report.units[i] = text->units[i];
    }
    for (int i = 0; i < 6; ++i)
        if (!memchr(text->messages[i], 0, sizeof text->messages[i])) return 0;
    dialog->report.port_blocked = text->messages[0];
    dialog->report.port_full = text->messages[1];
    dialog->report.city_full = text->messages[2];
    dialog->report.produced = text->messages[3];
    dialog->report.to_city = text->messages[4];
    dialog->insufficient_gold = text->messages[5];
    dialog->report.display = remember_report_display;
    dialog->report.context = dialog;
    return 1;
}

static int repeat_city(W1HumanProduction *dialog, W1Edition edition, W1SavedGame *game, int16_t index)
{
    dialog->map_mark_count = 0;
    int side = game->production.player;
    return w1_repeat_city_production(&game->production.cities[index],
                                     edition == W1_RETAIL_210 && game->enhance[side],
                                     &game->player_records[side].gold);
}

static int process_human_city_reports(W1HumanProduction *dialog, W1Edition edition, W1SavedGame *game)
{
    W1Production *world = &game->production;
    if (dialog->resume_after_order) {
        dialog->resume_after_order = 0;
        /* Re-entering the single-report routine at index 79 resets its cursor.
         * The bulk loop and a warning within an ongoing scan visit the last city. */
        if (!dialog->repeat_remaining && dialog->next_city == W1_CITY_COUNT - 1) {
            dialog->next_city = 0;
            return 0;
        }
    }
    while (dialog->next_city < W1_CITY_COUNT) {
        int16_t city = dialog->next_city++;
        dialog->message[0] = 0;
        int shown = w1_report_city_production(edition, world, &dialog->report, city,
                                              dialog->message, sizeof dialog->message);
        if (shown && dialog->repeat_remaining) {
            if (!world->cities[city].remaining) repeat_city(dialog, edition, game, city);
        } else if (shown) {
            dialog->report.selected_city = city;
            dialog->awaiting_order = 1;
        }
        if (dialog->notice || dialog->awaiting_order) return 1;
    }
    return 0;
}

int w1_begin_production_reports(W1HumanProduction *dialog, W1Edition edition, W1SavedGame *game)
{
    dialog->next_city = 0;
    dialog->map_mark_count = 0;
    dialog->notice = dialog->awaiting_order = dialog->repeat_remaining = dialog->resume_after_order = 0;
    return process_human_city_reports(dialog, edition, game);
}

int w1_answer_production_report(W1HumanProduction *dialog, W1Edition edition, W1SavedGame *game,
                                enum W1ProductionChoice choice)
{
    if (dialog->notice) {
        if (choice != W1_ACKNOWLEDGE_NOTICE) return 1;
        dialog->notice = 0;
        if (dialog->awaiting_order) return 1;
    } else if (dialog->awaiting_order) {
        if (choice == W1_STOP_PRODUCTION) {
            w1_cancel_city_vector(&game->production, &dialog->report);
        } else if (choice == W1_REPEAT_UNIT || choice == W1_REPEAT_REMAINING) {
            dialog->repeat_remaining = choice == W1_REPEAT_REMAINING;
            if (!repeat_city(dialog, edition, game, dialog->report.selected_city)) {
                snprintf(dialog->message, sizeof dialog->message, "%s", dialog->insufficient_gold);
                dialog->notice = 1;
            }
        } else return 1;
        dialog->awaiting_order = 0;
        dialog->resume_after_order = 1;
        if (dialog->notice) return 1;
    } else return 0;
    return process_human_city_reports(dialog, edition, game);
}
