# cshell

A small shell written in C.

![Shell project](assets/shell.png)

## Build and run

    make          # build
    ./cshell      # start the shell
    make test     # run the tests
    make debug    # build with memory checks

## How it works

    line of text -> lexer -> expand -> execute

| File             | Job                             |
| ---------------- | ------------------------------- |
| `src/main.c`     | read lines, prompt, script mode |
| `src/lexer.c`    | cut a line into tokens          |
| `src/expand.c`   | `$VAR` and `* ? [ ]`            |
| `src/execute.c`  | run commands, pipes and lists   |
| `src/redirect.c` | `<` `>` `>>` `2>&1`             |
| `src/builtins.c` | `cd` `echo` `pwd` `exit` ...    |
| `src/history.c`  | `history`, `!!`, `!N`           |
| `src/jobs.c`     | background processes            |
| `src/util.c`     | memory and string helpers       |

Start reading at `main.c`, then follow `run_line()` in `execute.c`.

## Limits

- No `if`, `for`, `while` or functions.
- `$VAR` is not split into several words.
- All variables are environment variables.
