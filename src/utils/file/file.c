#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

char *read_file(const char *pwd, size_t *file_len)
{
    int fd = open(pwd, O_RDONLY);
    if (fd == -1)
        return NULL;

    struct stat st;
    if (stat(pwd, &st) == -1)
    {
        close(fd);
        return NULL;
    }

    char *buffer = malloc(st.st_size + 1);
    if (!buffer)
    {
        close(fd);
        return NULL;
    }

    ssize_t total_read = 0;
    ssize_t bytes_read;

    while (total_read < st.st_size)
    {
        bytes_read = read(fd, buffer + total_read, st.st_size - total_read);

        if (bytes_read <= 0)
        {
            free(buffer);
            close(fd);
            return NULL;
        }
        total_read += bytes_read;
    }

    buffer[st.st_size] = '\0';
    close(fd);

    *file_len = st.st_size;
    return buffer;
}
