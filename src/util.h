/* Small helpers used everywhere. */
#ifndef UTIL_H
#define UTIL_H

#include <stddef.h>

/* Like malloc/realloc/strdup, but exit if there is no memory. */
void *xmalloc(size_t size);
void *xrealloc(void *ptr, size_t size);
char *xstrdup(const char *s);

/* A string that grows as you add characters. */
struct str {
    char  *data;
    size_t len, cap;
};

void str_init(struct str *s);
void str_add_char(struct str *s, char c);
void str_add(struct str *s, const char *text);

#endif
