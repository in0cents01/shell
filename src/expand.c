#include <ctype.h>
#include <glob.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "expand.h"
#include "util.h"

void args_add(struct args *a, char *text)
{
    if (a->count + 2 > a->cap) {
        a->cap = a->cap ? a->cap * 2 : 8;
        a->items = xrealloc(a->items, a->cap * sizeof(char *));
    }
    a->items[a->count++] = text;
    a->items[a->count] = NULL;
}

void args_free(struct args *a)
{
    for (int i = 0; i < a->count; i++)
        free(a->items[i]);
    free(a->items);
}

static int is_name_char(char c)
{
    return isalnum((unsigned char)c) || c == '_';
}

static void add_number(struct str *out, long number)
{
    char buffer[32];

    snprintf(buffer, sizeof(buffer), "%ld", number);
    str_add(out, buffer);
}

/* `p` points just after a '$'. Returns where to continue reading. */
static const char *expand_one(const struct shell *sh, const char *p,
                              struct str *out)
{
    if (*p == '?') { add_number(out, sh->status);    return p + 1; }
    if (*p == '$') { add_number(out, getpid());      return p + 1; }
    if (*p == '!') { add_number(out, sh->last_bg);   return p + 1; }

    int braces = (*p == '{');
    const char *start = p + braces;
    const char *end = start;

    while (is_name_char(*end))
        end++;

    if (end == start || (braces && *end != '}')) {
        str_add_char(out, '$');         /* not a variable: keep the '$' */
        return p;
    }

    struct str name;

    str_init(&name);
    for (const char *c = start; c < end; c++)
        str_add_char(&name, *c);

    const char *value = getenv(name.data);

    if (value)
        str_add(out, value);
    free(name.data);
    return end + braces;
}

char *expand_variables(const struct shell *sh, const struct token *t)
{
    struct str out;
    const char *p = t->text;

    str_init(&out);
    while (*p) {
        if (*p == '$' && !t->literal[p - t->text])
            p = expand_one(sh, p + 1, &out);
        else
            str_add_char(&out, *p++);
    }
    return out.data;
}

void expand_word(const struct shell *sh, const struct token *t,
                 struct args *out)
{
    char *text = expand_variables(sh, t);

    if (!t->quoted && text[0] == '\0') {    /* unset $VAR: no word at all */
        free(text);
        return;
    }
    if (t->quoted || !strpbrk(text, "*?[")) {
        args_add(out, text);
        return;
    }

    glob_t matches;

    /* GLOB_NOCHECK: if nothing matches, keep the pattern itself. */
    if (glob(text, GLOB_NOCHECK, NULL, &matches) == 0) {
        for (size_t i = 0; i < matches.gl_pathc; i++)
            args_add(out, xstrdup(matches.gl_pathv[i]));
        globfree(&matches);
        free(text);
    } else {
        args_add(out, text);
    }
}
