/* The state of the running shell, shared by all parts. */
#ifndef SHELL_H
#define SHELL_H

#include <sys/types.h>

#define MAX_JOBS    256
#define MAX_HISTORY 512

struct shell {
    int   status;               /* exit status of the last command: $? */
    int   should_exit;          /* set by the `exit` builtin */

    pid_t jobs[MAX_JOBS];       /* running background processes */
    int   job_count;
    pid_t last_bg;              /* $! */

    char *history[MAX_HISTORY];
    int   history_count;

    char *previous_dir;         /* used by `cd -` */
};

#endif
