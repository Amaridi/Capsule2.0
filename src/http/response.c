#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>

#include "request.h"
#include <stdlib.h>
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

char *build_response(int status, const char *msg, const void *body,
                     size_t len_body, char *method, const char *content_type,
                     const char *date, const char *server_name, size_t *response_len,
                     int keep_alive)
{
    if (!response_len)
        return NULL;

    char headers[MAX_SIZE];
    size_t headers_len;
    const char *connection_header = keep_alive ? "keep-alive" : "close";
    
    if (content_type && len_body > 0)
    {
        headers_len = snprintf(headers, sizeof(headers),
                 "HTTP/1.1 %d %s\r\n"
                 "Date: %s\r\n"
                 "Content-Type: %s\r\n"
                 "Content-Length: %zu\r\n"
                 "Connection: %s\r\n"
                 "Server: %s\r\n"
                 "\r\n",
                 status, msg, date, content_type, len_body, connection_header, server_name);
    }
    else
    {
        headers_len = snprintf(headers, sizeof(headers),
                 "HTTP/1.1 %d %s\r\n"
                 "Date: %s\r\n"
                 "Content-Length: %zu\r\n"
                 "Connection: %s\r\n"
                 "Server: %s\r\n"
                 "\r\n",
                 status, msg, date, len_body, connection_header, server_name);
    }

    // Calculate total size needed
    size_t total_len = headers_len;
    if (method && strcmp(method, "GET") == 0 && len_body > 0 && body)
    {
        total_len += len_body;
    }

    // Allocate buffer for complete response
    char *response = malloc(total_len);
    if (!response)
        return NULL;

    // Copy headers
    memcpy(response, headers, headers_len);

    // Copy body if needed (only for GET, not HEAD)
    if (method && strcmp(method, "GET") == 0 && len_body > 0 && body)
    {
        memcpy(response + headers_len, body, len_body);
    }

    *response_len = total_len;
    return response;
}

