#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"

void *xrealloc(void *ptr, size_t size)
{
    void *result = realloc(ptr, size ? size : 1);

    if (!result) {
        fputs("cshell: out of memory\n", stderr);
        exit(1);
    }
    return result;
}

void *xmalloc(size_t size)
{
    return xrealloc(NULL, size);
}

char *xstrdup(const char *s)
{
    return strcpy(xmalloc(strlen(s) + 1), s);
}

void str_init(struct str *s)
{
    s->len = 0;
    s->cap = 32;
    s->data = xmalloc(s->cap);
    s->data[0] = '\0';
}

void str_add_char(struct str *s, char c)
{
    if (s->len + 2 > s->cap) {
        s->cap *= 2;
        s->data = xrealloc(s->data, s->cap);
    }
    s->data[s->len++] = c;
    s->data[s->len] = '\0';
}

void str_add(struct str *s, const char *text)
{
    while (*text)
        str_add_char(s, *text++);
}
