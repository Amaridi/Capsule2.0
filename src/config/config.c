#define _POSIX_C_SOURCE 200809L

#include "config.h"

#include <getopt.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../utils/string/string.h"

struct option options[] = { { "pid_file", required_argument, NULL, 'f' },
                            { "server_name", required_argument, NULL, 's' },
                            { "port", required_argument, NULL, 'p' },
                            { "ip", required_argument, NULL, 'i' },
                            { "root_dir", required_argument, NULL, 'r' },
                            { "default_file", required_argument, NULL, 'd' },
                            { "log_file", required_argument, NULL, 'o' },
                            { "log", required_argument, NULL, 'l' },
                            { "daemon", required_argument, NULL, 'a' },
                            { NULL, 0, NULL, 0 } };

static int daemon_init(struct config *res, char *optarg)
{
    if (res->daemon != NO_OPTION)
    {
        return 1;
    }

    if (strcmp(optarg, "start") == 0)
    {
        res->daemon = START;
        return 0;
    }
    else if (strcmp(optarg, "stop") == 0)
    {
        res->daemon = STOP;
        return 0;
    }
    else if (strcmp(optarg, "restart") == 0)
    {
        res->daemon = RESTART;
        return 0;
    }
    else
    {
        return 1;
    }
}

static void log_init(struct config *res, char *optarg)
{
    if (optarg != NULL)
    {
        if (strcmp(optarg, "true") == 0)
        {
            res->log = 1;
        }
        else if (strcmp(optarg, "false") == 0)
        {
            res->log = 0;
        }
        else
        {
            res->log = 0;
        }
    }
}

static struct config *init_config(void)
{
    struct config *res = calloc(1, sizeof(struct config));
    res->servers = calloc(1, sizeof(struct server_config));
    res->log = 1;
    res->daemon = NO_OPTION;
    res->log_file = NULL;
    res->pid_file = NULL;

    res->servers->port = NULL;
    res->servers->ip = NULL;
    res->servers->root_dir = NULL;
    res->servers->server_name = NULL;
    res->servers->default_file = strdup("index.html");

    return res;
}

static char *char_case(char *str, const char *optarg)
{
    // all argument of a same type : 'char *'

    if (str != NULL)
    {
        free(str);
    }
    char *new = strdup(optarg);
    return new;
}

static struct config *is_correct(struct config *res)
{
    // ERROR cases
    // pid_file is only required if daemon mode is used
    if (res->servers->port == NULL
        || res->servers->ip == NULL || res->servers->root_dir == NULL
        || res->servers->server_name == NULL)
    {
        config_destroy(res);
        return NULL;
    }
    
    // pid_file required only for daemon mode
    if (res->daemon != NO_OPTION && res->pid_file == NULL)
    {
        config_destroy(res);
        return NULL;
    }

    // verfication before returning res

    if (res->daemon != NO_OPTION)
    {
        if (res->log_file == NULL)
        {
            res->log_file = strdup("capsule.log");
        }
    }

    return res;
}

struct config *parse_configuration(int argc, char **argv)
{
    struct config *res = init_config();
    char ch;
    while ((ch = getopt_long(argc, argv, "fspirdola", options, NULL)) != -1)
    {
        switch (ch)
        {
        case 'f':
            res->pid_file = char_case(res->pid_file, optarg);
            break;

        case 's':
            res->servers->server_name = string_create(optarg, strlen(optarg));
            break;

        case 'p':
            res->servers->port = char_case(res->servers->port, optarg);
            break;

        case 'i':
            res->servers->ip = char_case(res->servers->ip, optarg);
            break;

        case 'r':
            res->servers->root_dir = char_case(res->servers->root_dir, optarg);
            break;

        case 'd':
            if (optarg != NULL)
            {
                res->servers->default_file =
                    char_case(res->servers->default_file, optarg);
            }
            break;
        case 'o':
            if (optarg != NULL)
            {
                res->log_file = char_case(res->log_file, optarg);
            }
            break;

        case 'l':
            log_init(res, optarg);
            break;

        case 'a':
            if (daemon_init(res, optarg) == 1)
            {
                config_destroy(res);
                return NULL;
            }
            break;

        default:
            config_destroy(res);
            return NULL;
        }
    }

    return is_correct(res);
}

void config_destroy(struct config *config)
{
    if (config == NULL)
        return;

    free(config->pid_file);
    free(config->log_file);

    if (config->servers != NULL)
    {
        if (config->servers->server_name != NULL)
        {
            free(config->servers->server_name->data);
            free(config->servers->server_name);
        }
        free(config->servers->port);
        free(config->servers->ip);
        free(config->servers->root_dir);
        free(config->servers->default_file);

        free(config->servers);
    }

    free(config);
}

