/*
 * A line is made of lists, lists are made of pipelines,
 * and pipelines are made of commands:
 *
 *     a | b && c ; d &
 *     ^^^^^            pipeline
 *     ^^^^^^^^^^       list (ends at ; or &)
 */
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "builtins.h"
#include "execute.h"
#include "expand.h"
#include "jobs.h"
#include "redirect.h"
#include "util.h"

/* One command, ready to run. */
struct command {
    struct args      assignments;   /* NAME=value before the command */
    struct args      argv;
    struct redirect *redirects;
    int              redirect_count;
};

/* ---------- building a command from tokens ---------- */

static int is_assignment(const struct token *t)
{
    const char *p = t->text;

    if (!isalpha((unsigned char)*p) && *p != '_')
        return 0;
    while (isalnum((unsigned char)*p) || *p == '_')
        p++;
    return *p == '=' && !t->literal[p - t->text];
}

static void command_free(struct command *cmd)
{
    for (int i = 0; i < cmd->redirect_count; i++)
        free(cmd->redirects[i].path);
    free(cmd->redirects);
    args_free(&cmd->assignments);
    args_free(&cmd->argv);
}

static void command_build(const struct shell *sh, const struct token *t,
                          int count, struct command *cmd)
{
    memset(cmd, 0, sizeof(*cmd));
    cmd->redirects = xmalloc(count * sizeof(*cmd->redirects));

    for (int i = 0; i < count; i++) {
        if (t[i].type == TOK_REDIRECT) {
            struct redirect *r = &cmd->redirects[cmd->redirect_count++];

            r->type = t[i].redirect;
            r->fd = t[i].fd;
            r->target_fd = t[i].target_fd;
            r->path = NULL;
            if (r->type != REDIR_DUP)   /* the next word is the filename */
                r->path = expand_variables(sh, &t[++i]);
        } else if (cmd->argv.count == 0 && is_assignment(&t[i])) {
            args_add(&cmd->assignments, expand_variables(sh, &t[i]));
        } else {
            expand_word(sh, &t[i], &cmd->argv);
        }
    }
}

static void set_variables(const struct args *assignments)
{
    for (int i = 0; i < assignments->count; i++) {
        char *equals = strchr(assignments->items[i], '=');

        *equals = '\0';
        setenv(assignments->items[i], equals + 1, 1);
        *equals = '=';
    }
}

/* ---------- running one command ---------- */

/* fork() for a child that may run external programs. */
static pid_t start_child(void)
{
    fflush(stdout);                 /* or the child prints it again */

    pid_t pid = fork();

    if (pid < 0)
        perror("cshell: fork");
    if (pid == 0) {
        signal(SIGINT, SIG_DFL);    /* Ctrl-C should stop the child */
        signal(SIGQUIT, SIG_DFL);
    }
    return pid;
}

/* Runs inside a child process and never returns. */
static void exec_program(struct command *cmd)
{
    set_variables(&cmd->assignments);
    execvp(cmd->argv.items[0], cmd->argv.items);

    int error = errno;

    fprintf(stderr, "cshell: %s: %s\n", cmd->argv.items[0], strerror(error));
    _exit(error == ENOENT ? 127 : 126);
}

/* A builtin runs in the shell, so `cd` and `exit` really work. */
static int run_builtin(struct shell *sh, builtin_fn builtin,
                       struct command *cmd)
{
    struct args old = {0};
    int count = cmd->assignments.count;

    /* Remember old values so `X=1 builtin` does not change X forever. */
    for (int i = 0; i < count; i++) {
        char *name = xstrdup(cmd->assignments.items[i]);
        *strchr(name, '=') = '\0';

        const char *value = getenv(name);
        struct str saved;

        str_init(&saved);
        str_add(&saved, name);
        if (value) {
            str_add_char(&saved, '=');
            str_add(&saved, value);
        }
        args_add(&old, saved.data);
        free(name);
    }
    set_variables(&cmd->assignments);

    int status = builtin(sh, cmd->argv.count, cmd->argv.items);

    for (int i = count - 1; i >= 0; i--) {
        char *equals = strchr(old.items[i], '=');

        if (equals) {
            *equals = '\0';
            setenv(old.items[i], equals + 1, 1);
        } else {
            unsetenv(old.items[i]);
        }
    }
    args_free(&old);
    return status;
}

/*
 * Run one command and return its exit status.
 * `in_child` means we are already in a forked process (part of a pipe).
 */
static int run_command(struct shell *sh, const struct token *t, int count,
                       int in_child)
{
    struct command cmd;
    int status = 0;

    command_build(sh, t, count, &cmd);

    const char *name = cmd.argv.count ? cmd.argv.items[0] : NULL;
    builtin_fn builtin = name ? find_builtin(name) : NULL;

    if (name && !builtin) {                     /* external program */
        pid_t pid = in_child ? 0 : start_child();

        if (pid == 0) {
            if (redirect_apply(cmd.redirects, cmd.redirect_count) < 0)
                _exit(1);
            exec_program(&cmd);
        }
        status = pid < 0 ? 1 : wait_for(pid);
    } else if (redirect_apply(cmd.redirects, cmd.redirect_count) < 0) {
        status = 1;
    } else {
        if (builtin)
            status = run_builtin(sh, builtin, &cmd);
        else
            set_variables(&cmd.assignments);    /* just NAME=value */
        redirect_undo(cmd.redirects, cmd.redirect_count);
    }

    command_free(&cmd);
    return status;
}

/* ---------- pipelines ---------- */

static int run_pipeline(struct shell *sh, const struct token *t, int count)
{
    pid_t *pids = xmalloc(count * sizeof(pid_t));
    int started = 0, start = 0, input = -1, status = 1;

    for (int i = 0; i <= count; i++) {
        if (i < count && t[i].type != TOK_PIPE)
            continue;

        int last = (i == count);

        if (last && started == 0) {             /* no pipe at all */
            free(pids);
            return run_command(sh, t, count, 0);
        }

        int fds[2] = { -1, -1 };

        if (!last && pipe(fds) < 0) {
            perror("cshell: pipe");
            break;
        }

        pid_t pid = start_child();

        if (pid == 0) {
            if (input >= 0) {                   /* read from the left */
                dup2(input, STDIN_FILENO);
                close(input);
            }
            if (!last) {                        /* write to the right */
                close(fds[0]);
                dup2(fds[1], STDOUT_FILENO);
                close(fds[1]);
            }
            int result = run_command(sh, t + start, i - start, 1);

            fflush(stdout);
            _exit(result);
        }

        if (input >= 0)
            close(input);
        if (!last)
            close(fds[1]);
        input = fds[0];
        if (pid < 0)
            break;
        pids[started++] = pid;
        start = i + 1;
    }

    if (input >= 0)
        close(input);

    /* The status of a pipeline is the status of its last command. */
    for (int i = 0; i < started; i++)
        status = wait_for(pids[i]);

    free(pids);
    return status;
}

/* ---------- lists: && || & ; ---------- */

static void run_and_or(struct shell *sh, const struct token *t, int count)
{
    enum token_type previous = TOK_SEMI;
    int start = 0;

    for (int i = 0; i <= count && !sh->should_exit; i++) {
        if (i < count && t[i].type != TOK_AND && t[i].type != TOK_OR)
            continue;

        int skip = (previous == TOK_AND && sh->status != 0) ||
                   (previous == TOK_OR  && sh->status == 0);

        if (!skip)
            sh->status = run_pipeline(sh, t + start, i - start);
        if (i < count)
            previous = t[i].type;
        start = i + 1;
    }
}

static void run_in_background(struct shell *sh, const struct token *t,
                              int count)
{
    pid_t pid = start_child();

    if (pid == 0) {
        setpgid(0, 0);              /* Ctrl-C must not reach it */

        int null = open("/dev/null", O_RDONLY);

        if (null >= 0) {
            dup2(null, STDIN_FILENO);
            close(null);
        }
        run_and_or(sh, t, count);
        fflush(stdout);
        _exit(sh->status);
    }
    if (pid > 0)
        jobs_add(sh, pid);
    sh->status = pid < 0;
}

/* Check the whole line first, so we never run half of a broken line. */
static int check_syntax(const struct token_list *list)
{
    int words = 0;                  /* parts in the current command */
    enum token_type previous = TOK_SEMI;

    for (int i = 0; i < list->count; i++) {
        const struct token *t = &list->items[i];

        if (t->type == TOK_WORD) {
            words++;
        } else if (t->type == TOK_REDIRECT) {
            words++;
            if (t->redirect != REDIR_DUP &&
                (++i >= list->count || list->items[i].type != TOK_WORD)) {
                fputs("cshell: syntax error: missing filename\n", stderr);
                return -1;
            }
        } else {
            if (words == 0) {
                fputs("cshell: syntax error near operator\n", stderr);
                return -1;
            }
            words = 0;
        }
        previous = t->type;
    }
    if (previous == TOK_PIPE || previous == TOK_AND || previous == TOK_OR) {
        fputs("cshell: syntax error: unfinished command\n", stderr);
        return -1;
    }
    return 0;
}

void run_line(struct shell *sh, const char *line)
{
    struct token_list list;

    if (lex(line, &list) < 0) {
        sh->status = 2;
        return;
    }
    if (check_syntax(&list) < 0) {
        sh->status = 2;
        token_list_free(&list);
        return;
    }

    int start = 0;

    for (int i = 0; i <= list.count && !sh->should_exit; i++) {
        if (i < list.count && list.items[i].type != TOK_SEMI &&
            list.items[i].type != TOK_AMP)
            continue;

        if (i > start) {
            if (i < list.count && list.items[i].type == TOK_AMP)
                run_in_background(sh, list.items + start, i - start);
            else
                run_and_or(sh, list.items + start, i - start);
        }
        start = i + 1;
    }
    token_list_free(&list);
}
