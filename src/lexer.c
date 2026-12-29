#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lexer.h"
#include "util.h"

/* The word we are currently reading. */
struct word {
    struct str text;
    struct str literal;
    int quoted;
};

static void word_start(struct word *w)
{
    str_init(&w->text);
    str_init(&w->literal);
    w->quoted = 0;
}

static void word_add(struct word *w, char c, int is_literal)
{
    str_add_char(&w->text, c);
    str_add_char(&w->literal, (char)is_literal);
}

static struct token *push(struct token_list *list, enum token_type type)
{
    if (list->count == list->cap) {
        list->cap = list->cap ? list->cap * 2 : 16;
        list->items = xrealloc(list->items, list->cap * sizeof(*list->items));
    }
    struct token *t = &list->items[list->count++];

    memset(t, 0, sizeof(*t));
    t->type = type;
    return t;
}

/* Save the current word as a token (if there is one) and start a new one. */
static void word_end(struct word *w, struct token_list *list)
{
    if (w->text.len > 0 || w->quoted) {     /* '' is a real, empty word */
        struct token *t = push(list, TOK_WORD);

        t->text = w->text.data;
        t->literal = w->literal.data;
        t->quoted = w->quoted;
    } else {
        free(w->text.data);
        free(w->literal.data);
    }
    word_start(w);
}

/* Read '...' or "...". Returns the position after the closing quote. */
static const char *read_quoted(const char *p, struct word *w)
{
    char quote = *p++;

    w->quoted = 1;
    while (*p && *p != quote) {
        if (quote == '\'') {
            word_add(w, *p++, 1);
        } else if (*p == '\\' && p[1] && strchr("\"\\$`", p[1])) {
            word_add(w, p[1], 1);
            p += 2;
        } else {
            word_add(w, *p++, 0);       /* $NAME still works inside "..." */
        }
    }
    if (!*p) {
        fputs("cshell: syntax error: missing closing quote\n", stderr);
        return NULL;
    }
    return p + 1;
}

/* True if the word is a plain number, like the 2 in "2>file". */
static int is_fd_number(const struct word *w)
{
    if (w->quoted || w->text.len == 0 || w->text.len > 3)
        return 0;
    for (size_t i = 0; i < w->text.len; i++)
        if (!isdigit((unsigned char)w->text.data[i]))
            return 0;
    return 1;
}

static const char *read_redirect(const char *p, struct word *w,
                                 struct token_list *list)
{
    int fd = -1;

    if (is_fd_number(w)) {
        fd = atoi(w->text.data);
        w->text.len = 0;                /* the number is not a word */
    }
    word_end(w, list);

    struct token *t = push(list, TOK_REDIRECT);

    t->fd = fd >= 0 ? fd : (*p == '<' ? 0 : 1);

    if (*p == '<') {
        t->redirect = REDIR_IN;
        return p + 1;
    }
    if (p[1] == '>') {
        t->redirect = REDIR_APPEND;
        return p + 2;
    }
    if (p[1] == '&' && isdigit((unsigned char)p[2])) {
        t->redirect = REDIR_DUP;
        t->target_fd = p[2] - '0';
        return p + 3;
    }
    t->redirect = REDIR_OUT;
    return p + 1;
}

static const char *read_operator(const char *p, struct token_list *list)
{
    if (p[0] == '|' && p[1] == '|') { push(list, TOK_OR);  return p + 2; }
    if (p[0] == '&' && p[1] == '&') { push(list, TOK_AND); return p + 2; }
    if (p[0] == '|')                { push(list, TOK_PIPE); return p + 1; }
    if (p[0] == '&')                { push(list, TOK_AMP);  return p + 1; }
    push(list, TOK_SEMI);
    return p + 1;
}

int lex(const char *line, struct token_list *out)
{
    const char *p = line;
    struct word w;

    memset(out, 0, sizeof(*out));
    word_start(&w);

    while (p && *p) {
        if (*p == ' ' || *p == '\t') {
            word_end(&w, out);
            p++;
        } else if (*p == '#' && w.text.len == 0 && !w.quoted) {
            break;                      /* comment */
        } else if (*p == '\'' || *p == '"') {
            p = read_quoted(p, &w);
        } else if (*p == '\\' && p[1]) {
            w.quoted = 1;
            word_add(&w, p[1], 1);
            p += 2;
        } else if (*p == '<' || *p == '>') {
            p = read_redirect(p, &w, out);
        } else if (strchr("|&;", *p)) {
            word_end(&w, out);
            p = read_operator(p, out);
        } else {
            word_add(&w, *p++, 0);
        }
    }

    word_end(&w, out);
    free(w.text.data);
    free(w.literal.data);

    if (!p) {
        token_list_free(out);
        return -1;
    }
    return 0;
}

void token_list_free(struct token_list *list)
{
    for (int i = 0; i < list->count; i++) {
        free(list->items[i].text);
        free(list->items[i].literal);
    }
    free(list->items);
    memset(list, 0, sizeof(*list));
}
