#include <errno.h>
#include <stdio.h>
#include <sys/wait.h>

#include "jobs.h"

int wait_for(pid_t pid)
{
    int status;

    while (waitpid(pid, &status, 0) < 0)
        if (errno != EINTR)
            return 1;

    if (WIFSIGNALED(status))
        return 128 + WTERMSIG(status);
    return WEXITSTATUS(status);
}

void jobs_add(struct shell *sh, pid_t pid)
{
    sh->last_bg = pid;
    if (sh->job_count < MAX_JOBS)
        sh->jobs[sh->job_count++] = pid;
}

void jobs_remove_finished(struct shell *sh)
{
    int kept = 0;

    for (int i = 0; i < sh->job_count; i++)
        if (waitpid(sh->jobs[i], NULL, WNOHANG) == 0)   /* still running */
            sh->jobs[kept++] = sh->jobs[i];
    sh->job_count = kept;
}

void jobs_print(const struct shell *sh)
{
    for (int i = 0; i < sh->job_count; i++)
        printf("[%d] %ld\n", i + 1, (long)sh->jobs[i]);
}

void jobs_wait_all(struct shell *sh)
{
    for (int i = 0; i < sh->job_count; i++)
        wait_for(sh->jobs[i]);
    sh->job_count = 0;
}
