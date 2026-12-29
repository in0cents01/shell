#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "builtins.h"
#include "history.h"
#include "jobs.h"
#include "util.h"

static int do_echo(struct shell *sh, int argc, char **argv)
{
    (void)sh;
    int newline = !(argc > 1 && strcmp(argv[1], "-n") == 0);
    int first = newline ? 1 : 2;

    for (int i = first; i < argc; i++)
        printf("%s%s", i > first ? " " : "", argv[i]);
    if (newline)
        putchar('\n');
    return 0;
}

static int do_cd(struct shell *sh, int argc, char **argv)
{
    const char *target = argc > 1 ? argv[1] : getenv("HOME");

    if (target && strcmp(target, "-") == 0)
        target = sh->previous_dir;
    if (!target) {
        fputs("cshell: cd: no directory to go to\n", stderr);
        return 1;
    }

    char *current = getcwd(NULL, 0);

    if (chdir(target) != 0) {
        fprintf(stderr, "cshell: cd: %s: %s\n", target, strerror(errno));
        free(current);
        return 1;
    }
    free(sh->previous_dir);
    sh->previous_dir = current;
    return 0;
}

static int do_pwd(struct shell *sh, int argc, char **argv)
{
    (void)sh; (void)argc; (void)argv;
    char *cwd = getcwd(NULL, 0);

    if (!cwd) {
        perror("cshell: pwd");
        return 1;
    }
    puts(cwd);
    free(cwd);
    return 0;
}

static int do_export(struct shell *sh, int argc, char **argv)
{
    (void)sh;
    for (int i = 1; i < argc; i++) {
        char *equals = strchr(argv[i], '=');

        if (!equals)
            continue;       /* every variable is already exported */

        *equals = '\0';
        int failed = setenv(argv[i], equals + 1, 1);
        *equals = '=';

        if (failed) {
            fprintf(stderr, "cshell: export: bad name: %s\n", argv[i]);
            return 1;
        }
    }
    return 0;
}

static int do_history(struct shell *sh, int argc, char **argv)
{
    (void)argc; (void)argv;
    history_print(sh);
    return 0;
}

static int do_jobs(struct shell *sh, int argc, char **argv)
{
    (void)argc; (void)argv;
    jobs_remove_finished(sh);
    jobs_print(sh);
    return 0;
}

static int do_wait(struct shell *sh, int argc, char **argv)
{
    (void)argc; (void)argv;
    jobs_wait_all(sh);
    return 0;
}

static int do_exit(struct shell *sh, int argc, char **argv)
{
    sh->should_exit = 1;
    return argc > 1 ? atoi(argv[1]) & 0xff : sh->status;
}

/* To add a new builtin, write a function above and add one line here. */
static const struct {
    const char *name;
    builtin_fn  run;
} BUILTINS[] = {
    { "echo",    do_echo    },
    { "cd",      do_cd      },
    { "pwd",     do_pwd     },
    { "export",  do_export  },
    { "history", do_history },
    { "jobs",    do_jobs    },
    { "wait",    do_wait    },
    { "exit",    do_exit    },
};

builtin_fn find_builtin(const char *name)
{
    for (size_t i = 0; i < sizeof(BUILTINS) / sizeof(BUILTINS[0]); i++)
        if (strcmp(name, BUILTINS[i].name) == 0)
            return BUILTINS[i].run;
    return NULL;
}
