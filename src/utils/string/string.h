#ifndef STRING_H
#define STRING_H

#include <stddef.h>

struct string
{
    char *data;
    size_t len;
};

struct string *string_create(const char *data, size_t len);
void string_destroy(struct string *str);

#endif /* STRING_H */

