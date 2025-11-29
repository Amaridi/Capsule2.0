
#define _POSIX_C_SOURCE 200809L

#include <err.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "config/config.h"
#include "daemon/daemon.h"
#include "server/core_server.h"
#include "utils/file/file.h"
#include "utils/string/string.h"

static void signal_handler(int signal)
{
    switch (signal)
    {
    case SIGINT: {
        stop_exe();
        fflush(stdout);
        break;
    }
    default:
        break;
    }
}

int main(int argc, char *argv[])
{
    struct config *res = parse_configuration(argc, argv);
    if (!res)
        return 2;

    
    


    if (res->daemon != NO_OPTION)
    {
        if (res->daemon == START)
            daemon_start(res->pid_file);
        else if (res->daemon == STOP)
        {
            daemon_stop(res->pid_file);
            config_destroy(res);
            return 0;
        }
        else
        {
            daemon_restart(res->pid_file);
        }
    }

    struct sigaction siga;
    siga.sa_handler =
        signal_handler; // we link our handler function to the struct
    if (sigaction(SIGINT, &siga, NULL) == -1)
        return 1;

    int socket_fd = create_and_bind(res->servers->ip, res->servers->port);
    if (socket_fd == -1)
        errx(1, "something happened");

    const char *server_name_str =
        res->servers->server_name ? res->servers->server_name->data : "HTTPd";
    start_server(socket_fd, res->servers->root_dir, res->log_file, res->log,
                 server_name_str);
    close(socket_fd);

    config_destroy(res);

    return 0;
}
