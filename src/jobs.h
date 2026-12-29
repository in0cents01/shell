/* Background processes started with `&`. */
#ifndef JOBS_H
#define JOBS_H

#include "shell.h"

/* Wait for one process and return its exit status. */
int  wait_for(pid_t pid);

void jobs_add(struct shell *sh, pid_t pid);
void jobs_remove_finished(struct shell *sh);
void jobs_print(const struct shell *sh);
void jobs_wait_all(struct shell *sh);

#endif
