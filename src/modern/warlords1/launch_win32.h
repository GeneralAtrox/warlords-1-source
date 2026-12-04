#ifndef WARLORDS1_LAUNCH_WIN32_H
#define WARLORDS1_LAUNCH_WIN32_H

#include <stddef.h>

/* Double-click start on Windows. Finds the owner's Warlords folder (beside
 * this program, the remembered folder, the usual GOG folder, or one the
 * player picks), builds SCENARIO.DAT from its original program and fills in
 * the two paths the board needs. Saved games go beside this program. */
int w1_prepare_launch(char *tables, char *pictures, size_t size);
/* Send messages that would go to a console to warlords.log beside the program. */
void w1_open_launch_log(void);
/* Tell the player that the game could not start, quoting the log. */
void w1_report_launch_failure(const char *summary);
/* A console started us with arguments: show its messages there. */
void w1_attach_parent_console(void);

#endif
