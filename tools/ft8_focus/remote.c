// SPDX-License-Identifier: LGPL-2.1-or-later
#include "remote_server.c"

/* Enter after the panel's control lease check. The real scheduler still delivers the command. */
bool fixture_command(const char *command, const char *arg) {
    return app_ft8_cmd(command, arg);
}

void fixture_status(char *buf, size_t size) {
    ft8_status_t s;
    ft8_window_status(&s);
    ft8_status_line(buf, size, &s);
}

uint32_t fixture_last_id(void) {
    return ft8_ids;
}

/* The line the panel pages get for a row */
void fixture_row_line(char *buf, size_t n, const cell_data_t *cd) {
    ft8_row_line(buf, n, 1, cd);
}
