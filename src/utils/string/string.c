#include "string.h"

#include <stdlib.h>
#include <string.h>

struct string *string_create(const char *data, size_t len)
{
    if (!data)
        return NULL;

    struct string *str = malloc(sizeof(struct string));
    if (!str)
        return NULL;

    str->data = malloc(len + 1);
    if (!str->data)
    {
        free(str);
        return NULL;
    }

    memcpy(str->data, data, len);
    str->data[len] = '\0';
    str->len = len;

    return str;
}

void string_destroy(struct string *str)
{
    if (str)
    {
        free(str->data);
        free(str);
    }
}

