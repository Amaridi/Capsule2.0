#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>

#include "request.h"

#define MAX_SIZE 4096

void send_response(int fd_cli, int status, const char *msg, const void *body,
                  size_t len_body, char *method, const char *content_type,char* date,const char *server_name)
{


    char buff[MAX_SIZE];
    if (content_type && len_body > 0)
    {
        snprintf(buff, sizeof(buff),
                 "HTTP/1.1 %d %s\r\n"
                 "Date: %s\r\n"
                 "Content-Type: %s\r\n"
                 "Content-Length: %zu\r\n"
                 "Connection: close\r\n"
                 "Server: %s\r\n"
                 "\r\n",
                 status, msg, date, content_type, len_body, server_name);
    }
    else
    {
        snprintf(buff, sizeof(buff),
                 "HTTP/1.1 %d %s\r\n"
                 "Date: %s\r\n"
                 "Content-Length: %zu\r\n"
                 "Connection: close\r\n"
                 "Server: %s\r\n"
                 "\r\n",
                 status, msg, date, len_body, server_name);
    }

    ssize_t sent = send(fd_cli, buff, strlen(buff), 0);
    if (sent < 0 || (size_t)sent != strlen(buff))
    {
        // Error sending headers, connection may be closed
        return;
    }

    if ((method != NULL) && (strcmp(method, "GET") == 0))
    {
        if (len_body > 0 && body != NULL)
        {
            sent = send(fd_cli, body, len_body, 0);
            if (sent < 0 || (size_t)sent != len_body)
            {
                // Error sending body
                return;
            }
        }
    }
    return;    
}
// Send body only for GET method, not for HEAD

