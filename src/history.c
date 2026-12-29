#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "history.h"
#include "util.h"

void history_add(struct shell *sh, const char *line)
{
    if (sh->history_count == MAX_HISTORY) {     /* full: drop the oldest */
        free(sh->history[0]);
        memmove(sh->history, sh->history + 1,
                (MAX_HISTORY - 1) * sizeof(char *));
        sh->history_count--;
    }
    sh->history[sh->history_count++] = xstrdup(line);
}

void history_print(const struct shell *sh)
{
    for (int i = 0; i < sh->history_count; i++)
        printf("%5d  %s\n", i + 1, sh->history[i]);
}

void history_free(struct shell *sh)
{
    for (int i = 0; i < sh->history_count; i++)
        free(sh->history[i]);
}

char *history_expand(const struct shell *sh, const char *line)
{
    long number;
    const char *rest;

    if (line[0] == '!' && line[1] == '!') {
        number = sh->history_count;
        rest = line + 2;
    } else if (line[0] == '!' && isdigit((unsigned char)line[1])) {
        char *end;

        number = strtol(line + 1, &end, 10);
        rest = end;
    } else {
        return xstrdup(line);
    }

    if (number < 1 || number > sh->history_count) {
        fputs("cshell: no such command in history\n", stderr);
        return NULL;
    }

    struct str result;

    str_init(&result);
    str_add(&result, sh->history[number - 1]);
    str_add(&result, rest);
    return result.data;
}
