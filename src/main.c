/* cshell: a small shell. Reads lines and runs them. */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "execute.h"
#include "history.h"
#include "jobs.h"
#include "util.h"

/* Does nothing: it only stops Ctrl-C from killing the shell. */
static void on_interrupt(int signal_number)
{
    (void)signal_number;
}

static void setup_signals(void)
{
    struct sigaction action = {0};

    action.sa_handler = on_interrupt;   /* no SA_RESTART: input stops */
    sigaction(SIGINT, &action, NULL);
    signal(SIGQUIT, SIG_IGN);
}

static void print_prompt(void)
{
    char *cwd = getcwd(NULL, 0);
    const char *home = getenv("HOME");
    size_t n = home ? strlen(home) : 0;

    if (cwd && n > 1 && strncmp(cwd, home, n) == 0 &&
        (cwd[n] == '/' || cwd[n] == '\0'))
        printf("~%s$ ", cwd + n);
    else
        printf("%s$ ", cwd ? cwd : "?");
    fflush(stdout);
    free(cwd);
}

/* Returns the next line (caller frees), or NULL at end of input. */
static char *read_line(FILE *input)
{
    struct str line;
    int c;

    str_init(&line);
    errno = 0;
    while ((c = fgetc(input)) != EOF && c != '\n')
        str_add_char(&line, (char)c);

    if (c == EOF && ferror(input) && errno == EINTR) {  /* Ctrl-C */
        clearerr(input);
        putchar('\n');
        line.data[0] = '\0';
        return line.data;
    }
    if (c == EOF && line.len == 0) {
        free(line.data);
        return NULL;
    }
    return line.data;
}

static void run_input(struct shell *sh, FILE *input, int interactive)
{
    while (!sh->should_exit) {
        jobs_remove_finished(sh);
        if (interactive)
            print_prompt();

        char *line = read_line(input);

        if (!line) {
            if (interactive)
                putchar('\n');
            break;
        }
        if (interactive && line[0] == '!') {
            char *expanded = history_expand(sh, line);

            free(line);
            if (!expanded)
                continue;
            line = expanded;
            puts(line);
        }
        if (line[0]) {
            run_line(sh, line);
            history_add(sh, line);
        }
        free(line);
    }
}

int main(int argc, char **argv)
{
    static struct shell sh;         /* static: starts as all zeros */
    FILE *input = stdin;
    int interactive = 0;

    if (argc > 1) {                 /* script mode */
        input = fopen(argv[1], "re");
        if (!input) {
            fprintf(stderr, "cshell: %s: %s\n", argv[1], strerror(errno));
            return 127;
        }
    } else {
        interactive = isatty(STDIN_FILENO);
        /* Read byte by byte, so child programs get the rest of stdin. */
        setvbuf(stdin, NULL, _IONBF, 0);
    }

    if (interactive)
        setup_signals();

    run_input(&sh, input, interactive);

    if (input != stdin)
        fclose(input);
    history_free(&sh);
    free(sh.previous_dir);
    return sh.status;
}
