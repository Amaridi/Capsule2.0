#ifndef BUFFER_H
#define BUFFER_H

#include <stddef.h>
#include <sys/types.h>

struct dynamic_buffer
{
    char *data;
    size_t size;
    size_t used;
};

struct dynamic_buffer *buffer_create(void);
int buffer_append(struct dynamic_buffer *buf, const void *data, size_t len);
ssize_t buffer_read_from_socket(struct dynamic_buffer *buf, int socket_fd);
void buffer_destroy(struct dynamic_buffer *buf);
const char *buffer_get_data(const struct dynamic_buffer *buf);
size_t buffer_get_size(const struct dynamic_buffer *buf);

#endif /* BUFFER_H */

