#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "redirect.h"

static int apply_one(const struct redirect *r)
{
    if (r->type == REDIR_DUP) {
        if (dup2(r->target_fd, r->fd) < 0) {
            fprintf(stderr, "cshell: %d: %s\n", r->target_fd, strerror(errno));
            return -1;
        }
        return 0;
    }

    int flags = O_RDONLY;

    if (r->type == REDIR_OUT)    flags = O_WRONLY | O_CREAT | O_TRUNC;
    if (r->type == REDIR_APPEND) flags = O_WRONLY | O_CREAT | O_APPEND;

    int file = open(r->path, flags, 0666);

    if (file < 0 || dup2(file, r->fd) < 0) {
        fprintf(stderr, "cshell: %s: %s\n", r->path, strerror(errno));
        if (file >= 0)
            close(file);
        return -1;
    }
    if (file != r->fd)
        close(file);
    return 0;
}

int redirect_apply(struct redirect *list, int count)
{
    fflush(stdout);
    for (int i = 0; i < count; i++) {
        /* -1 here means the fd was not open before */
        list[i].saved_fd = fcntl(list[i].fd, F_DUPFD_CLOEXEC, 10);
        if (apply_one(&list[i]) < 0) {
            redirect_undo(list, i + 1);
            return -1;
        }
    }
    return 0;
}

void redirect_undo(struct redirect *list, int count)
{
    fflush(stdout);
    for (int i = count - 1; i >= 0; i--) {
        if (list[i].saved_fd >= 0) {
            dup2(list[i].saved_fd, list[i].fd);
            close(list[i].saved_fd);
        } else {
            close(list[i].fd);
        }
    }
}
