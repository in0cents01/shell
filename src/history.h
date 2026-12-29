/* Command history, kept in memory. */
#ifndef HISTORY_H
#define HISTORY_H

#include "shell.h"

void history_add(struct shell *sh, const char *line);
void history_print(const struct shell *sh);
void history_free(struct shell *sh);

/*
 * Replace a leading "!!" or "!N" with the old command.
 * Returns a new string (caller frees), or NULL if that command is missing.
 */
char *history_expand(const struct shell *sh, const char *line);

#endif
