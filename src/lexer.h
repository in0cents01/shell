/* Step 1: cut a line of text into tokens. Nothing is expanded here. */
#ifndef LEXER_H
#define LEXER_H

enum token_type {
    TOK_WORD,
    TOK_PIPE,       /* |  */
    TOK_AND,        /* && */
    TOK_OR,         /* || */
    TOK_SEMI,       /* ;  */
    TOK_AMP,        /* &  */
    TOK_REDIRECT    /* <  >  >>  N>&M */
};

enum redirect_type { REDIR_IN, REDIR_OUT, REDIR_APPEND, REDIR_DUP };

struct token {
    enum token_type type;

    /* Only for TOK_WORD */
    char *text;
    char *literal;      /* literal[i] = 1: text[i] must not be expanded */
    int   quoted;       /* had quotes or a backslash: do not glob */

    /* Only for TOK_REDIRECT */
    enum redirect_type redirect;
    int fd;             /* the fd being redirected */
    int target_fd;      /* for REDIR_DUP */
};

struct token_list {
    struct token *items;
    int count, cap;
};

/* Returns 0 on success, -1 on a syntax error (already printed). */
int  lex(const char *line, struct token_list *out);
void token_list_free(struct token_list *list);

#endif
