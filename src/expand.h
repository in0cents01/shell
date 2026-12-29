/* Step 2: turn word tokens into final strings ($VAR and * ? [ ]). */
#ifndef EXPAND_H
#define EXPAND_H

#include "lexer.h"
#include "shell.h"

/* A list of strings that always ends with NULL, ready for execvp(). */
struct args {
    char **items;
    int count, cap;
};

/* Takes ownership of `text`. */
void  args_add(struct args *a, char *text);
void  args_free(struct args *a);

/* Expand $VARIABLES only. The caller frees the result. */
char *expand_variables(const struct shell *sh, const struct token *t);

/* Expand variables and globs, adding zero or more strings to `out`. */
void  expand_word(const struct shell *sh, const struct token *t,
                  struct args *out);

#endif
