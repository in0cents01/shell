/* Commands that run inside the shell itself (cd, echo, ...). */
#ifndef BUILTINS_H
#define BUILTINS_H

#include "shell.h"

typedef int (*builtin_fn)(struct shell *sh, int argc, char **argv);

/* Returns NULL if `name` is not a builtin. */
builtin_fn find_builtin(const char *name);

#endif
