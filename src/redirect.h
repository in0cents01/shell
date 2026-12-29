/* <  >  >>  N>&M */
#ifndef REDIRECT_H
#define REDIRECT_H

#include "lexer.h"

struct redirect {
    enum redirect_type type;
    int   fd;
    int   target_fd;    /* for REDIR_DUP */
    char *path;         /* for the others */
    int   saved_fd;     /* copy of the old fd, for undo */
};

/* Apply in order. On error, undo what was done and return -1. */
int  redirect_apply(struct redirect *list, int count);

/* Put the old file descriptors back. */
void redirect_undo(struct redirect *list, int count);

#endif
