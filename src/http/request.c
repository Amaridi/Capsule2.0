
#define _POSIX_C_SOURCE 200809L

#include "request.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

int status_is_good(char *line)
{
    int cmp_space = 0;
    int i = 0;
    while (line[i] != '\0')
    {
        if (cmp_space > 2)
            return 0;
        if (line[i] == ' ')
        {
            cmp_space++;
        }
        if (line[i] == '\n' || line[i] == '\r')
        {
            return 0;
        }
        i++;
    }

    return 1;
}

struct request *init_request(void)
{
    struct request *req = calloc(1, sizeof(struct request));
    req->method = NULL;
    req->target = NULL;
    req->version = NULL;
    // HTTP headers
    req->host = NULL;
    req->connection = NULL;

    return req;
}

void free_request(struct request *req)
{
    if (req->method != NULL)
        free(req->method);
    if (req->target != NULL)
        free(req->target);
    if (req->version != NULL)
        free(req->version);
    if (req->host != NULL)
        free(req->host);
    if (req->connection != NULL)
        free(req->connection);

    free(req);
}

// TODO: Implement and use throughout the codebase

void fill_request_line(char *first_line, struct request *req)
{
    char *token;
    char *rest = first_line;
    int cmp = 0;
    while (((token = strtok_r(rest, " ", &rest)) != NULL) && cmp < 3)
    {
        if (cmp == 0)
        {
            req->method = strdup(token);
        }
        else if (cmp == 1)
        {
            req->target = strdup(token);
        }
        else if (cmp == 2)
        {
	   size_t len = strlen(token);
       	   if (len > 0 && (token[len - 1] == '\r' || token[len - 1] == '\n' || token[len - 1] == ' '))
       	   {
        	    token[len - 1] = '\0';
     	   }	
            req->version = strdup(token);
        }
        cmp++;
    }
}

int field_name_is_good(char *f_name)
{
    size_t i = 0;
    while (f_name[i] != '\0')
    {
        if (f_name[i] == ' ')
            return 0;
        i++;
    }

    return 1;
}

static int strcase(char *str1, char *str2)
{
    size_t i = 0;
    while (str1[i] != '\0' && str2[i] != '\0')
    {
        if (tolower(str1[i]) != tolower(str2[i]))
        {
            return 1;
        }
        i++;
    }
    return str1[i] - str2[i];
}

struct request *build_request(char *message)
{
    char *rest1 = message;
    char *first_line = strtok_r(rest1, "\r\n", &rest1);
    if (status_is_good(first_line) == 0)
        return NULL;

    struct request *req = init_request();
    fill_request_line(first_line, req);
    char *line_h;

    // Process HTTP headers
    while ((line_h = strtok_r(NULL, "\r\n", &rest1)))
    {
        if (line_h[0] == '\r' && line_h[1] == '\n')
            // Body handling for future implementation
            break;
        char *save_ptr;

        char *name = strtok_r(line_h, ":", &save_ptr);
        char *value = strtok_r(NULL, "", &save_ptr);
        // Process each header line
        if (!name || !value)
            continue;

        if (field_name_is_good(name) == 0)
        {
            free_request(req);
            return NULL;
        }
        while (*value == ' ')
            value++;

        if (strcase(name, "HOST") == 0)
        {
            req->host = strdup(value);
        }
        else if (strcase(name, "CONNECTION") == 0)
        {
            req->connection = strdup(value);
        }
    }

    if (!req->host)
    {
        free_request(req);
        return NULL;
    }

    return req;
}
