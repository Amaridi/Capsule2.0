#ifndef CONFIG_H
#define CONFIG_H

#include "../utils/string/string.h"

enum daemon_option
{
    NO_OPTION,
    START,
    STOP,
    RESTART
};

struct server_config
{
    char *port;
    char *ip;
    char *root_dir;
    struct string *server_name;
    char *default_file;
};

struct config
{
    char *pid_file;
    char *log_file;
    int log;
    enum daemon_option daemon;
    struct server_config *servers;
};

struct config *parse_configuration(int argc, char **argv);
void config_destroy(struct config *config);

#endif /* CONFIG_H */

