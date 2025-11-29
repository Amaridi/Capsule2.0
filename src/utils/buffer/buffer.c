#include "buffer.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>

#define INITIAL_BUFFER_SIZE 1024
#define MAX_BUFFER_SIZE (10 * 1024 * 1024) // 10MB max

struct dynamic_buffer *buffer_create(void)
{
    struct dynamic_buffer *buf = malloc(sizeof(struct dynamic_buffer));
    if (!buf)
        return NULL;

    buf->data = malloc(INITIAL_BUFFER_SIZE);
    if (!buf->data)
    {
        free(buf);
        return NULL;
    }

    buf->size = INITIAL_BUFFER_SIZE;
    buf->used = 0;
    return buf;
}

int buffer_append(struct dynamic_buffer *buf, const void *data, size_t len)
{
    if (!buf || !data)
        return -1;

    // Check if we need to grow the buffer
    while (buf->used + len > buf->size)
    {
        if (buf->size >= MAX_BUFFER_SIZE)
            return -1; // Buffer too large

        size_t new_size = buf->size * 2;
        if (new_size > MAX_BUFFER_SIZE)
            new_size = MAX_BUFFER_SIZE;

        char *new_data = realloc(buf->data, new_size);
        if (!new_data)
            return -1;

        buf->data = new_data;
        buf->size = new_size;
    }

    memcpy(buf->data + buf->used, data, len);
    buf->used += len;
    return 0;
}

ssize_t buffer_read_from_socket(struct dynamic_buffer *buf, int socket_fd)
{
    if (!buf)
        return -1;

    char temp[4096];
    ssize_t bytes_read = recv(socket_fd, temp, sizeof(temp) - 1, 0);

    if (bytes_read < 0)
    {
        if (errno == EAGAIN || errno == EWOULDBLOCK)
            return 0; // No data available (non-blocking)
        return -1; // Error
    }

    if (bytes_read == 0)
        return 0; // Connection closed

    temp[bytes_read] = '\0';

    if (buffer_append(buf, temp, bytes_read) < 0)
        return -1;

    return bytes_read;
}

void buffer_destroy(struct dynamic_buffer *buf)
{
    if (buf)
    {
        free(buf->data);
        free(buf);
    }
}

const char *buffer_get_data(const struct dynamic_buffer *buf)
{
    if (!buf)
        return NULL;
    return buf->data;
}

size_t buffer_get_size(const struct dynamic_buffer *buf)
{
    if (!buf)
        return 0;
    return buf->used;
}

