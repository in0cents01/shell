/* Step 3: run the tokens. */
#ifndef EXECUTE_H
#define EXECUTE_H

#include "shell.h"

/* Run one line of input and update sh->status. */
void run_line(struct shell *sh, const char *line);

#endif
