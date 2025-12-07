#include "logger.h"
#include "../http/request.h"
#include <stdio.h>
#include <time.h>
#include <string.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <stddef.h>


void log_message_response(const char *client_ip, const char *date_str,
                         struct request *req, int status, const char *server_name,
                         const char *log_file, int log)
{
    if (log == 1)
    {
        if (log_file != NULL)
        {
            FILE *file = fopen(log_file, "a");
            if (file == NULL)
            {
                return;
            }
            fprintf(file, "%s [%s] responding with %d to %s for %s on %s\n",
                    date_str, server_name, status, client_ip, req->method,
                    req->target);
            fclose(file);
        }
        else
        {
            fprintf(stdout, "%s [%s] responding with %d to %s for %s on %s\n",
                    date_str, server_name, status, client_ip, req->method,
                    req->target);
        }
    }
}

void log_message_request(const char *client_ip, const char *date_str,
                        struct request *req, const char *server_name,
                        const char *log_file, int log)
{
    if (log == 1)
    {
        if (log_file != NULL)
        {
            FILE *file = fopen(log_file, "a");
            if (file == NULL)
            {
                return;
            }
            fprintf(file, "%s [%s] received %s on %s from %s\n", date_str,
                    server_name, req->method, req->target, client_ip);
            fclose(file);
        }
        else
        {
            fprintf(stdout, "%s [%s] received %s on %s from %s\n", date_str,
                    server_name, req->method, req->target, client_ip);
        }
    }
}

