#define _POSIX_C_SOURCE 200112L

#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "../http/response.h"
#include "../http/request.h"
#include "../utils/file/file.h"
#include "../utils/mime/mime.h"
#include "../utils/buffer/buffer.h"
#include "../utils/date/get_date.h"
#include "../logger/logger.h"
#include <netinet/in.h>
#include <arpa/inet.h>

struct server_context
{
    volatile int running;
    char *root_dir;
};

static struct server_context *server_ctx = NULL;

void stop_exe(void)
{
    if (server_ctx)
        server_ctx->running = 0;
}

static int set_non_blocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1)
        return -1;

    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1)
        return -1;

    return 0;
}


// get the client ip address
static char *get_client_ip(int client_fd)
{
    struct sockaddr_in addr;
    socklen_t addr_len = sizeof(addr);
    // get the client ip address from the socket
    if (getpeername(client_fd, (struct sockaddr *)&addr, &addr_len) == -1)
        return NULL;

    // allocate memory for the ip address
    char *ip = malloc(INET_ADDRSTRLEN);
    if (!ip)
        return NULL;

    // convert the ip address from binary to string
    if (inet_ntop(AF_INET, &addr.sin_addr, ip, INET_ADDRSTRLEN) == NULL)
    {
        free(ip);
        return NULL;
    }

    return ip;
}

static void respond_and_log(int client_fd, const char *client_ip,
                           struct request *req, int status, const char *msg,
                           const void *body, size_t body_len,
                           const char *mime_type, const char *server_name,
                           const char *log_file, int log)
{
    char *date_str = get_date();
    if (!date_str)
        date_str = "Unknown Date";

    send_response(client_fd, status, msg, body, body_len, req->method, mime_type,
                 date_str, server_name);

    if (req && client_ip)
    {
        log_message_response(client_ip, date_str, req, status, server_name,
                            log_file, log);
    }

    free(date_str);
}


int create_and_bind(const char *node, const char *service)
{
    struct addrinfo hints = { 0 };
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    struct addrinfo *res = NULL;

    if (getaddrinfo(node, service, &hints, &res) == -1)
    {
        return -1;
    }

    int sockfd = -1;

    for (struct addrinfo *p = res; p != NULL; p = p->ai_next)
    {
        sockfd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (sockfd == -1)
            continue;

        int yes = 1;
        if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) == -1)
        {
            close(sockfd);
            continue;
        }

        if (bind(sockfd, p->ai_addr, p->ai_addrlen) != -1)
            break;

        close(sockfd);
        sockfd = -1;
    }

    freeaddrinfo(res);

    return sockfd;
}

static char *build_file_path(const char *root_dir, const char *target)
{
    if (!root_dir || !target)
        return NULL;

    // Calculate required size
    size_t root_len = strlen(root_dir);
    size_t target_len = strlen(target);
    size_t total_len = root_len + target_len + 2; // +2 for '/' and '\0'

    char *path = malloc(total_len);
    if (!path)
        return NULL;

    snprintf(path, total_len, "%s/%s", root_dir, target);
    return path;
}

static ssize_t safe_send(int fd, const void *buf, size_t len)
{
    size_t total_sent = 0;
    while (total_sent < len)
    {
        ssize_t sent = send(fd, (const char *)buf + total_sent, len - total_sent, 0);
        if (sent < 0)
        {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                continue; // Retry for non-blocking sockets
            return -1; // Error
        }
        if (sent == 0)
            return total_sent; // Connection closed
        total_sent += sent;
    }
    return (ssize_t)total_sent;
}

static void communicate(int client_fd, const char *root_dir,
                       const char *log_file, int log, const char *server_name)
{
    // Get client IP address
    char *client_ip = get_client_ip(client_fd);
    if (!client_ip)
        client_ip = strdup("unknown");

    // Set client socket to non-blocking
    if (set_non_blocking(client_fd) == -1)
    {
        free(client_ip);
        close(client_fd);
        return;
    }

    // Use dynamic buffer for reading request
    struct dynamic_buffer *request_buf = buffer_create();
    if (!request_buf)
    {
        respond_and_log(client_fd, client_ip, NULL, 500, "Internal Server Error",
                       NULL, 0, NULL, server_name, log_file, log);
        free(client_ip);
        close(client_fd);
        return;
    }

    // Read request data
    ssize_t total_read = 0;
    ssize_t bytes_read;
    do
    {
        bytes_read = buffer_read_from_socket(request_buf, client_fd);
        if (bytes_read < 0)
        {
            buffer_destroy(request_buf);
            free(client_ip);
            close(client_fd);
            return;
        }
        total_read += bytes_read;
    } while (bytes_read > 0 && total_read < 8192); // Limit to prevent DoS

    if (total_read == 0)
    {
        buffer_destroy(request_buf);
        free(client_ip);
        close(client_fd);
        return;
    }

    // Process the HTTP request message
    // Note: build_request expects a null-terminated string, but our buffer
    // may not be null-terminated. We need to create a temporary string.
    size_t buf_size = buffer_get_size(request_buf);
    char *request_str = malloc(buf_size + 1);

    if (!request_str)
    {
        buffer_destroy(request_buf);
        respond_and_log(client_fd, client_ip, NULL, 500, "Internal Server Error",
                       NULL, 0, NULL, server_name, log_file, log);
        free(client_ip);
        close(client_fd);
        return;
    }
    memcpy(request_str, buffer_get_data(request_buf), buf_size);
    request_str[buf_size] = '\0';

    struct request *req = build_request(request_str);
    free(request_str);

    if (req == NULL)
    {
        buffer_destroy(request_buf);
        respond_and_log(client_fd, client_ip, NULL, 400, "Bad Request", NULL, 0,
                       NULL, server_name, log_file, log);
        free(client_ip);
        close(client_fd);
        return;
    }

    // Log the incoming request
    char *date_str = get_date();
    if (date_str)
    {
        log_message_request(client_ip, date_str, req, server_name, log_file, log);
        free(date_str);
    }

    if (strstr(req->version, "HTTP") == NULL)
    {
        free_request(req);
        buffer_destroy(request_buf);
        respond_and_log(client_fd, client_ip, NULL, 400, "Bad Request", NULL, 0,
                       NULL, server_name, log_file, log);
        free(client_ip);
        close(client_fd);
        return;
    }

    if ((strcmp(req->method, "GET") != 0) && (strcmp(req->method, "HEAD") != 0))
    {
        free_request(req);
        buffer_destroy(request_buf);
        respond_and_log(client_fd, client_ip, req, 405, "Method Not Allowed", NULL,
                       0, NULL, server_name, log_file, log);
        free(client_ip);
        close(client_fd);
        return;
    }

    if (strcmp(req->version, "HTTP/1.1") != 0)
    {
        free_request(req);
        buffer_destroy(request_buf);
        respond_and_log(client_fd, client_ip, req, 505, "HTTP Version Not Supported",
                       NULL, 0, NULL, server_name, log_file, log);
        free(client_ip);
        close(client_fd);
        return;
    }

    // Build file path dynamically
    char *file_path = build_file_path(root_dir, req->target);
    if (!file_path)
    {
        free_request(req);
        buffer_destroy(request_buf);
        respond_and_log(client_fd, client_ip, req, 500, "Internal Server Error",
                       NULL, 0, NULL, server_name, log_file, log);
        free(client_ip);
        close(client_fd);
        return;
    }

    struct stat st;
    if (stat(file_path, &st) == 0)
    {
        if (S_ISDIR(st.st_mode))
        {
            free(file_path);
            // Build path to index.html
            size_t path_len = strlen(root_dir) + strlen(req->target) + 14; // +14 for "/index.html\0"
            file_path = malloc(path_len);
            if (!file_path)
            {
                free_request(req);
                buffer_destroy(request_buf);
                respond_and_log(client_fd, client_ip, req, 500,
                               "Internal Server Error", NULL, 0, NULL, server_name,
                               log_file, log);
                free(client_ip);
                close(client_fd);
                return;
            }
            snprintf(file_path, path_len, "%s%s/index.html", root_dir, req->target);
        }
    }

    int fd_test = open(file_path, O_RDONLY);
    if (fd_test == -1)
    {
        free(file_path);
        free_request(req);
        buffer_destroy(request_buf);
        if (errno == EACCES)
            respond_and_log(client_fd, client_ip, req, 403, "Forbidden", NULL, 0,
                           NULL, server_name, log_file, log);
        else
            respond_and_log(client_fd, client_ip, req, 404, "Not Found", NULL, 0,
                           NULL, server_name, log_file, log);
        free(client_ip);
        close(client_fd);
        return;
    }

    close(fd_test);

    // Get MIME type for Content-Type header (before freeing file_path)
    const char *mime_type = get_mime_type(file_path);

    size_t body_len;
    char *body = read_file(file_path, &body_len);
    free(file_path);

    if (!body)
    {
        free_request(req);
        buffer_destroy(request_buf);
        respond_and_log(client_fd, client_ip, req, 500, "Internal Server Error",
                       NULL, 0, NULL, server_name, log_file, log);
        free(client_ip);
        close(client_fd);
        return;
    }

    // Send response with proper Content-Type
    respond_and_log(client_fd, client_ip, req, 200, "OK", body, body_len,
                   mime_type, server_name, log_file, log);

    free_request(req);
    free(body);
    free(client_ip);
    buffer_destroy(request_buf);
}

void start_server(int server_socket, char *root_dir, const char *log_file,
                 int log, const char *server_name)
{
    // Initialize server context
    server_ctx = malloc(sizeof(struct server_context));
    if (!server_ctx)
    {
        errx(1, "Failed to allocate server context");
        return;
    }
    server_ctx->running = 1;
    server_ctx->root_dir = root_dir;

    if (listen(server_socket, SOMAXCONN) == -1)
    {
        free(server_ctx);
        server_ctx = NULL;
        errx(1, "Failed to listen on socket");
        return;
    }

    while (server_ctx->running)
    {
        int cfd = accept(server_socket, NULL, NULL);
        if (cfd == -1)
        {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                continue; // No connection available, continue
            if (errno == EINTR)
                continue; // Interrupted by signal, continue
            break; // Real error, exit loop
        }

        communicate(cfd, root_dir, log_file, log, server_name);
        close(cfd);
    }

    free(server_ctx);
    server_ctx = NULL;
}
