#include <time.h>
#include <stdio.h>
#include <string.h>

#include <stdlib.h>
#include "get_date.h"

char *get_date(void)
{
    time_t timestamp = time(NULL);
    struct tm *pTime = gmtime(&timestamp);

    char *date = malloc(80);
    if (!date)
        return NULL;

    strftime(date, 80, "%a, %d %b %Y %H:%M:%S GMT", pTime);
    return date;
}